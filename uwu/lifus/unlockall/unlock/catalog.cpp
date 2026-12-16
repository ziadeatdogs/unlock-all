#include "lifus/unlockall/mem/Memory.h"
#include "lifus/unlockall/unlock/Catalog.h"
#include <array>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <system_error>

namespace uwu::sdk {
namespace {
std::optional<std::filesystem::path> installed_game() {
    constexpr std::wstring_view roots[] = {
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
    };
    for (const auto root : roots) {
        HKEY parent{};
        const auto root_name = std::wstring(root);
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, root_name.c_str(), 0, KEY_READ | KEY_ENUMERATE_SUB_KEYS, &parent) !=
            ERROR_SUCCESS)
            continue;
        for (DWORD index = 0; index < 4096; ++index) {
            std::array<wchar_t, 512> name{};
            DWORD name_length = static_cast<DWORD>(name.size());
            const auto enumerated = RegEnumKeyExW(parent, index, name.data(), &name_length, nullptr, nullptr,
                nullptr, nullptr);
            if (enumerated == ERROR_NO_MORE_ITEMS)
                break;
            if (enumerated != ERROR_SUCCESS)
                continue;
            HKEY entry{};
            if (RegOpenKeyExW(parent, name.data(), 0, KEY_QUERY_VALUE, &entry) != ERROR_SUCCESS)
                continue;
            struct close_key {
                HKEY key;
                ~close_key() { RegCloseKey(key); }
            } guard{entry};
            std::array<wchar_t, 512> display{};
            DWORD display_bytes = static_cast<DWORD>(display.size() * sizeof(wchar_t));
            if (RegQueryValueExW(entry, L"DisplayName", nullptr, nullptr, reinterpret_cast<BYTE*>(display.data()),
                    &display_bytes) != ERROR_SUCCESS)
                continue;
            if (std::wstring_view(display.data()).find(L"Rainbow Six Siege") == std::wstring_view::npos)
                continue;
            std::array<wchar_t, 32768> location{};
            DWORD location_bytes = static_cast<DWORD>(location.size() * sizeof(wchar_t));
            if (RegQueryValueExW(entry, L"InstallLocation", nullptr, nullptr,
                    reinterpret_cast<BYTE*>(location.data()), &location_bytes) != ERROR_SUCCESS)
                continue;
            const auto executable = std::filesystem::path(location.data()) / L"RainbowSix.exe";
            std::error_code ignored;
            if (std::filesystem::is_regular_file(executable, ignored))
                return std::filesystem::weakly_canonical(executable, ignored);
        }
        RegCloseKey(parent);
    }
    return std::nullopt;
}

std::string game_catalog() {
    const auto pid = game_pid();
    std::filesystem::path executable;
    unique_handle process;
    if (pid && *pid) {
        process.reset(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, *pid));
        if (!process)
            throw std::system_error(GetLastError(), std::system_category(), "game path access");
        std::array<wchar_t, 32768> buffer{};
        DWORD size = static_cast<DWORD>(buffer.size());
        if (!QueryFullProcessImageNameW(process.get(), 0, buffer.data(), &size))
            throw std::system_error(GetLastError(), std::system_category(), "game path lookup");
        executable = std::filesystem::path(std::wstring_view(buffer.data(), size));
    } else {
        // Reading the shop cache needs no live process, so offline catalog builds
        // resolve the install path from the uninstall registration instead.
        const auto installed = installed_game();
        if (!installed)
            throw std::runtime_error("a single running game is required");
        executable = *installed;
    }
    const auto name = executable.filename().wstring();
    if (_wcsicmp(name.c_str(), L"rainbowsix.exe") && _wcsicmp(name.c_str(), L"rainbowsix_vulkan.exe"))
        throw std::runtime_error("catalog target is not the game");
    const auto result = read_item_cache(find_item_cache(executable));
    if (process) {
        DWORD status{};
        if (!GetExitCodeProcess(process.get(), &status) || status != STILL_ACTIVE)
            throw std::runtime_error("game closed during catalog export");
    }
    return result;
}
}

int export_inventory_catalog(const std::filesystem::path& output) noexcept {
    auto temporary = output;
    temporary += L".tmp";
    auto error_path = output;
    error_path += L".error";
    try {
        const auto data = game_catalog();
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file.write(data.data(), static_cast<std::streamsize>(data.size())) || !file.flush())
            throw std::runtime_error("catalog output write failed");
        file.close();
        if (!MoveFileExW(
                temporary.c_str(), output.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("catalog output replacement failed");
        std::error_code ignored;
        std::filesystem::remove(error_path, ignored);
        return 0;
    } catch (const std::exception& error) {
        std::ofstream file(error_path, std::ios::binary | std::ios::trunc);
        file << error.what();
    } catch (...) {
    }
    std::error_code ignored;
    std::filesystem::remove(temporary, ignored);
    return 1;
}
}
