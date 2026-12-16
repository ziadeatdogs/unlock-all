#include "lifus/unlockall/unlock/Inventory.h"
#include "lifus/unlockall/unlock/Cfg.h"
#include "lifus/unlockall/unlock/Json.h"
#include "lifus/unlockall/log/Log.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string_view>

namespace uwu {
namespace {
std::string read_document(const std::filesystem::path& path, bool allow_empty = false) {
    const auto size = std::filesystem::file_size(path);
    if ((!size && !allow_empty) || size > inv::maximum_bytes)
        throw std::runtime_error("inventory document size is invalid");
    std::string body(static_cast<std::size_t>(size), '\0');
    std::ifstream file(path, std::ios::binary);
    if (!file.read(body.data(), static_cast<std::streamsize>(size)))
        throw std::runtime_error("inventory document read failed");
    return body;
}

bool guid(std::string_view text) {
    if (text.size() != 36)
        return false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = text[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-')
                return false;
        } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            return false;
        }
    }
    return true;
}

std::string normalized_guid(std::string_view text) {
    if (!guid(text))
        throw std::runtime_error("inventory identifier is invalid");
    std::string result(text);
    for (auto& c : result)
        if (c >= 'A' && c <= 'F')
            c += 'a' - 'A';
    return result;
}
}

inventory load_inventory(const std::filesystem::path& path) {
    inventory result;
    result.modified = std::filesystem::last_write_time(path);
    const auto bytes = std::filesystem::file_size(path);
    if (!bytes || bytes > inv::maximum_bytes)
        throw std::runtime_error("inventory file size is invalid");
    std::ifstream file(path, std::ios::binary);
    result.body.resize(static_cast<std::size_t>(bytes));
    if (!file.read(result.body.data(), static_cast<std::streamsize>(bytes)))
        throw std::runtime_error("inventory file read failed");
    const auto document = json::parse(result.body);
    if (document.kind != json::value::kind_type::object)
        throw std::runtime_error("inventory json or schema is invalid");
    const auto* items = document.find("items");
    if (!items || items->kind != json::value::kind_type::array || items->array.empty() ||
        items->array.size() > inv::maximum_items)
        throw std::runtime_error("inventory item count is invalid");
    std::set<std::string> identifiers;
    for (const auto& item : items->array) {
        if (item.kind != json::value::kind_type::object)
            throw std::runtime_error("inventory json or schema is invalid");
        const auto* id = item.find("itemId");
        const auto* quantity_value = item.find("quantity");
        const auto* modified = item.find("lastModified");
        const auto* expiration = item.find("expirationDate");
        const auto* details = item.find("expirationDetails");
        if (!id || id->kind != json::value::kind_type::string || !quantity_value ||
            quantity_value->kind != json::value::kind_type::number || !modified ||
            modified->kind != json::value::kind_type::string || !expiration || !details ||
            (details->kind != json::value::kind_type::object &&
                details->kind != json::value::kind_type::null_value))
            throw std::runtime_error("inventory json or schema is invalid");
        const auto identifier = normalized_guid(id->string);
        if (!identifiers.insert(identifier).second)
            throw std::runtime_error("inventory contains duplicate itemids");
        const auto quantity = quantity_value->number;
        if (!std::isfinite(quantity) || quantity < 0 || quantity > 2147483647 || std::floor(quantity) != quantity)
            throw std::runtime_error("inventory quantity is invalid");
        if (modified->string.empty() || modified->string.size() > 64)
            throw std::runtime_error("inventory lastmodified is invalid");
        if (expiration->kind != json::value::kind_type::null_value &&
            (expiration->kind != json::value::kind_type::string || expiration->string.size() > 64))
            throw std::runtime_error("inventory expirationdate is invalid");
    }
    result.items = items->array.size();
    if (std::filesystem::last_write_time(path) != result.modified ||
        std::filesystem::file_size(path) != bytes)
        throw std::runtime_error("inventory changed during validation");
    const auto digest = diagnostics::sha256(std::as_bytes(std::span(result.body.data(), result.body.size())));
    if (digest.empty())
        throw std::runtime_error("inventory digest failed");
    result.health =
        "{\"local\":true,\"items\":" + std::to_string(result.items) + ",\"sha256\":\"" + digest + "\"}";
    return result;
}

std::size_t generate_inventory(const std::filesystem::path& inventory, const std::filesystem::path& catalog) {
    const auto original = std::filesystem::exists(inventory)
        ? std::optional<std::string>(read_document(inventory, true))
        : std::nullopt;
    const auto catalog_document = json::parse(read_document(catalog));
    if (catalog_document.kind != json::value::kind_type::object ||
        catalog_document.required("verified").kind != json::value::kind_type::boolean ||
        !catalog_document.required("verified").boolean)
        throw std::runtime_error("catalog is not verified");
    const auto* catalog_items = catalog_document.find("items");
    if (!catalog_items || catalog_items->kind != json::value::kind_type::array)
        throw std::runtime_error("catalog count is invalid");
    if (catalog_items->array.empty() || catalog_items->array.size() > inv::maximum_items)
        throw std::runtime_error("catalog count is invalid");
    std::set<std::string> catalog_ids;
    for (const auto& value : catalog_items->array) {
        if (value.kind != json::value::kind_type::object)
            throw std::runtime_error("catalog entry is invalid");
        const auto* id = value.find("itemId");
        const auto* space = value.find("spaceId");
        if (!id || !space || id->kind != json::value::kind_type::string ||
            space->kind != json::value::kind_type::string)
            throw std::runtime_error("catalog is not verified");
        const auto identifier = normalized_guid(id->string);
        static_cast<void>(normalized_guid(space->string));
        if (!catalog_ids.insert(identifier).second)
            throw std::runtime_error("catalog contains duplicate itemids");
    }
    SYSTEMTIME time{};
    GetSystemTime(&time);
    std::array<char, 32> timestamp{};
    std::snprintf(timestamp.data(), timestamp.size(), "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ", time.wYear,
        time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
    std::string body;
    body.reserve(64 + catalog_ids.size() * 176);
    body += "{\"items\":[";
    bool first = true;
    for (const auto& identifier : catalog_ids) {
        if (!first)
            body += ',';
        first = false;
        body += "{\"itemId\":";
        body += json::quote(identifier);
        body += ",\"quantity\":1,\"lastModified\":";
        body += json::quote(timestamp.data());
        body += ",\"expirationDate\":null,\"expirationDetails\":null}";
    }
    body += "]}";
    if (body.size() > inv::maximum_bytes)
        throw std::runtime_error("generated inventory exceeds size limit");
    auto temporary = inventory;
    temporary += L".update.tmp";

    struct temporary_file {
        std::filesystem::path path;

        ~temporary_file() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{temporary};

    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    if (!output.write(body.data(), static_cast<std::streamsize>(body.size())) || !output.flush())
        throw std::runtime_error("inventory update write failed");
    output.close();
    static_cast<void>(load_inventory(temporary));
    if (original) {
        if (read_document(inventory, true) != *original)
            throw std::runtime_error("inventory changed during generation");
        auto backup = inventory;
        backup += L".previous";
        if (!ReplaceFileW(inventory.c_str(), temporary.c_str(), backup.c_str(),
                REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr))
            throw std::runtime_error("inventory replacement failed");
    } else if (!MoveFileExW(temporary.c_str(), inventory.c_str(), MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("inventory creation failed");
    return catalog_ids.size();
}
}
