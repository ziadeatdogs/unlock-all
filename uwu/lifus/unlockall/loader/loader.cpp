#include <windows.h>
#include <shlwapi.h>
#include <string>
#include <iterator>
#include <stdio.h>

#pragma comment(lib, "shlwapi.lib")

namespace {

std::wstring module_dir() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    PathRemoveFileSpecW(buf);
    return std::wstring(buf);
}

bool file_exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool copy_driver(const std::wstring& src, const std::wstring& dst) {
    if (!CopyFileW(src.c_str(), dst.c_str(), FALSE))
        return false;
    return file_exists(dst);
}

bool load_driver(const std::wstring& driver_path) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!scm)
        return false;

    auto close_scm = [&]() { CloseServiceHandle(scm); };

    SC_HANDLE svc = OpenServiceW(scm, L"lifus", SERVICE_ALL_ACCESS);
    if (!svc) {
        svc = CreateServiceW(
            scm, L"lifus", L"lifus",
            SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER,
            SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL,
            driver_path.c_str(), nullptr, nullptr, nullptr, nullptr, nullptr
        );
        if (!svc) {
            close_scm();
            return false;
        }
    }

    auto close_svc = [&]() { CloseServiceHandle(svc); };

    DWORD state{};
    SERVICE_STATUS_PROCESS ssp{};
    DWORD needed{};
    if (!QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&ssp),
                              sizeof(ssp), &needed)) {
        close_svc();
        close_scm();
        return false;
    }
    state = ssp.dwCurrentState;

    if (state != SERVICE_RUNNING) {
        if (!StartServiceW(svc, 0, nullptr)) {
            DWORD err = GetLastError();
            if (err != ERROR_SERVICE_ALREADY_RUNNING) {
                close_svc();
                close_scm();
                return false;
            }
        }
    }

    close_svc();
    close_scm();
    return true;
}

bool launch_unlocked_overlay(const std::wstring& app_dir) {
    std::wstring exe = app_dir + L"\\unlockall.exe";
    if (!file_exists(exe))
        return false;

    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = exe.c_str();
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) != FALSE;
}

} // namespace

int wmain(int argc, wchar_t* argv[]) {
    std::wstring app_dir = module_dir();
    std::wstring driver_src = app_dir + L"\\lifus.sys";

    if (!file_exists(driver_src)) {
        fwprintf(stderr, L"lifus.sys not found next to loader.exe\n");
        return 1;
    }

    wchar_t sys_dir[MAX_PATH]{};
    if (!GetSystemDirectoryW(sys_dir, static_cast<DWORD>(std::size(sys_dir)))) {
        fwprintf(stderr, L"cannot get system directory\n");
        return 1;
    }

    std::wstring driver_dst = std::wstring(sys_dir) + L"\\drivers\\lifus.sys";

    if (!copy_driver(driver_src, driver_dst)) {
        fwprintf(stderr, L"failed to install lifus.sys (admin required)\n");
        return 1;
    }

    if (!load_driver(driver_dst)) {
        fwprintf(stderr, L"failed to start lifus driver (test signing/DSE bypass required)\n");
        return 1;
    }

    if (!launch_unlocked_overlay(app_dir)) {
        fwprintf(stderr, L"failed to launch unlockall.exe\n");
        return 1;
    }

    return 0;
}
