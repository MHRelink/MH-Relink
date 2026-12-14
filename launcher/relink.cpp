#include <windows.h>
#include <commctrl.h>
#include <string>
#include "games.h"

static bool launch(HWND owner, const wchar_t* game) {
    wchar_t path[32768];
    DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!len || len >= ARRAYSIZE(path)) {
        MessageBoxW(owner, L"无法获取启动器路径。", L"MH-Relink", MB_ICONERROR);
        return false;
    }
    std::wstring folder(path, len);
    folder.resize(folder.rfind(L'\\') + 1);
    folder += game;
    std::wstring exe = folder + L"\\" + game + L".exe";
    std::wstring cmd = L"\"" + exe + L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        folder.c_str(), &startup, &process)) {
        auto error = GetLastError();
        auto message = L"无法启动（Windows 错误 " + std::to_wstring(error) + L"）\n" + exe +
                       L"\n请完整解压安装包，保留两个游戏子目录。";
        MessageBoxW(owner, message.c_str(), L"MH-Relink", MB_ICONERROR);
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

static INT_PTR CALLBACK choose(HWND dialog, UINT msg, WPARAM wp, LPARAM) {
    if (msg == WM_INITDIALOG) {
        auto instance = GetModuleHandleW(nullptr);
        int size = MulDiv(64, GetDpiForWindow(dialog), 96);
        for (int id : {ID_3U, ID_4U}) {
            HICON icon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(id), IMAGE_ICON, size, size, 0);
            BUTTON_IMAGELIST images{};
            images.himl = ImageList_Create(size, size, ILC_COLOR32, 1, 0);
            ImageList_AddIcon(images.himl, icon);
            DestroyIcon(icon);
            images.uAlign = BUTTON_IMAGELIST_ALIGN_TOP;
            images.margin.bottom = size / 6;
            Button_SetImageList(GetDlgItem(dialog, id), &images);
        }
        return TRUE;
    }
    if (msg == WM_COMMAND) {
        int id = LOWORD(wp);
        if (id == IDCANCEL) EndDialog(dialog, 0);
        else if (id == ID_3U || id == ID_4U) {
            if (launch(dialog, id == ID_3U ? L"MH3U" : L"MH4G-Relink")) EndDialog(dialog, 0);
        } else return FALSE;
        return TRUE;
    }
    if (msg == WM_DESTROY) {
        for (int id : {ID_3U, ID_4U}) {
            BUTTON_IMAGELIST images{};
            if (Button_GetImageList(GetDlgItem(dialog, id), &images)) ImageList_Destroy(images.himl);
        }
    }
    return FALSE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    return DialogBoxW(instance, MAKEINTRESOURCEW(1), nullptr, choose) == -1;
}
