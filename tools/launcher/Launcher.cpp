// The Windows launcher. The player picks their own copy of Quarrel; it is
// checked and imported (tools/importer/core/Install.h does both), and then Play
// starts squabble.exe in the chosen window mode and resolution. The player's
// name is the one the game's Settings menu changes, in the game's save folder.
//
// The assets go to the per-user folder (platform::PrefPath()), so a new build
// finds them again. A build whose importer has changed imports the same file
// once more. An up-to-date "assets" folder beside the program is used instead
// if there is one. launcher.ini in the per-user folder keeps the choices, and
// squabble.log there has the game's messages.
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "Resource.h"
#include "core/Install.h"
#include "engine/PlayerName.h"
#include "engine/ServerAddress.h"
#include "engine/TitleStorage.h"
#include "platform/Platform.h"

namespace fs = std::filesystem;
namespace imp = squabble::importer;

namespace {

constexpr wchar_t kTitle[] = L"Squabble Launcher";
constexpr wchar_t kIniSection[] = L"Launcher";

constexpr UINT WM_APP_PROGRESS = WM_APP + 1;  // wParam: percent
constexpr UINT WM_APP_PHASE = WM_APP + 2;     // lParam: new std::wstring, the status
constexpr UINT WM_APP_CHECKED = WM_APP + 3;   // wParam: AssetState
constexpr UINT WM_APP_IMPORTED = WM_APP + 4;  // lParam: new std::wstring, empty = done
constexpr UINT WM_APP_GAME_ENDED = WM_APP + 5;  // wParam: exit code

struct Mode {
    const wchar_t* label;
    const wchar_t* name;  // for --display
};
constexpr Mode kModes[] = {
    {L"Windowed", L"windowed"},
    {L"Full screen", L"fullscreen"},
    {L"Borderless full screen", L"borderless"},
};
constexpr int kWindowed = 0, kFullScreen = 1, kBorderless = 2;

struct Size {
    int w, h;
    bool operator==(const Size&) const = default;
};
constexpr Size kDefaultSize{1280, 720};  // the original's
constexpr Size kSizes[] = {{1280, 720},  {1366, 768},  {1600, 900},  {1920, 1080},
                           {2560, 1440}, {3200, 1800}, {3840, 2160}};

enum class State { Checking, NeedsFile, Importing, Ready, Playing };

HWND g_dialog;
State g_state = State::Checking;
std::thread g_worker;
std::atomic<bool> g_cancel{false};
bool g_closing = false;
fs::path g_programFolder, g_userFolder, g_assets;
std::vector<Size> g_listed;  // what the resolution list shows
std::wstring g_name;         // the saved player name
Size g_size = kDefaultSize;  // the choice, kept while Borderless hides it

std::wstring Widen(const std::string& utf8) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), nullptr, 0);
    std::wstring out(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), out.data(), n);
    return out;
}

std::string Narrow(const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), out.data(), n, nullptr, nullptr);
    return out;
}

void SetStatus(const std::wstring& text) { SetDlgItemTextW(g_dialog, IDC_STATUS, text.c_str()); }

std::wstring TextOf(int control) {
    std::wstring s(size_t(GetWindowTextLengthW(GetDlgItem(g_dialog, control))) + 1, L'\0');
    s.resize(size_t(GetDlgItemTextW(g_dialog, control, s.data(), int(s.size()))));
    return s;
}

// ---- settings ----

std::wstring IniPath() { return (g_userFolder / L"launcher.ini").wstring(); }

std::wstring ReadSetting(const wchar_t* key) {
    std::wstring s(4096, L'\0');
    s.resize(GetPrivateProfileStringW(kIniSection, key, L"", s.data(), DWORD(s.size()), IniPath().c_str()));
    return s;
}

void WriteSetting(const wchar_t* key, const std::wstring& value) {
    // A file that starts as UTF-16 stays so; the default would lose letters outside the local code page.
    const std::wstring path = IniPath();
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(f, "\xFF\xFE", 2, &written, nullptr);
        CloseHandle(f);
    }
    WritePrivateProfileStringW(kIniSection, key, value.c_str(), path.c_str());
}

// ---- player name ----

XBJam::CTitleStorage SaveFolder() { return XBJam::CTitleStorage(g_userFolder / L"save"); }

// Shows the saved name, which the game may have changed.
void LoadName() {
    g_name = Widen(XBJam::LoadPlayerName(SaveFolder()));
    SetDlgItemTextW(g_dialog, IDC_NAME, g_name.c_str());
}

// Saves what was typed, without what the game's font can't show, and shows the result.
void SaveName() {
    const std::wstring typed = TextOf(IDC_NAME);
    if (typed == g_name) return;
    const std::string name = XBJam::CleanPlayerName(Narrow(typed));
    if (const std::wstring clean = Widen(name); clean != typed) SetDlgItemTextW(g_dialog, IDC_NAME, clean.c_str());
    if (Widen(name) == g_name) return;
    if (XBJam::SavePlayerName(SaveFolder(), name)) g_name = Widen(name);
    else SetStatus(L"Your name could not be saved in\n" + (g_userFolder / L"save").wstring());
}

// ---- the server for online matches ----

void ShowServer(const std::string& address) {
    SetDlgItemTextW(g_dialog, IDC_SERVER, Widen(XBJam::ShownServerAddress(address)).c_str());
}

// Only another one than the default is saved, so that a later build can move the default.
std::string LoadServer() {
    const std::string address = XBJam::CleanServerAddress(Narrow(ReadSetting(L"Server")));
    return address.empty() ? XBJam::kDefaultServer : address;
}

// Saves what was typed and shows it cleaned up. What can't be an address is put back as it was.
void SaveServer() {
    const std::string address = XBJam::CleanServerAddress(Narrow(TextOf(IDC_SERVER)));
    const std::string saved = LoadServer();
    if (!address.empty() && address != saved)
        WriteSetting(L"Server", address == XBJam::kDefaultServer ? std::wstring() : Widen(address));
    if (address.empty()) MessageBeep(MB_ICONWARNING);
    ShowServer(address.empty() ? saved : address);
}

// ---- display choices ----

int SelectedMode() { return int(SendDlgItemMessageW(g_dialog, IDC_MODE, CB_GETCURSEL, 0, 0)); }

Size DesktopSize() {
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode))
        return {int(mode.dmPelsWidth), int(mode.dmPelsHeight)};
    return {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
}

bool DisplayHasMode(Size size) {
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &mode); ++i)
        if (Size{int(mode.dmPelsWidth), int(mode.dmPelsHeight)} == size) return true;
    return false;
}

// Window: every size. Full screen: those the display can switch to. Borderless: the desktop's.
void FillResolutions() {
    const int mode = SelectedMode();
    const Size desktop = DesktopSize();
    g_listed.clear();
    if (mode == kBorderless) {
        g_listed.push_back(desktop);
    } else {
        bool desktopListed = false;
        for (Size s : kSizes) {
            if (mode == kFullScreen && s != desktop && !DisplayHasMode(s)) continue;
            if (!desktopListed && desktop.w * desktop.h < s.w * s.h) g_listed.push_back(desktop), desktopListed = true;
            if (s == desktop) {
                if (desktopListed) continue;
                desktopListed = true;
            }
            g_listed.push_back(s);
        }
        if (!desktopListed) g_listed.push_back(desktop);
    }
    HWND list = GetDlgItem(g_dialog, IDC_RESOLUTION);
    SendMessageW(list, CB_RESETCONTENT, 0, 0);
    int select = -1;
    for (size_t i = 0; i < g_listed.size(); ++i) {
        std::wstring label = std::to_wstring(g_listed[i].w) + L" x " + std::to_wstring(g_listed[i].h);
        if (g_listed[i] == desktop) label += L" (this screen)";
        SendMessageW(list, CB_ADDSTRING, 0, LPARAM(label.c_str()));
        if (g_listed[i] == g_size) select = int(i);
    }
    if (select < 0) {  // not offered in this mode: the desktop's
        for (size_t i = 0; i < g_listed.size(); ++i)
            if (g_listed[i] == desktop) select = int(i);
    }
    SendMessageW(list, CB_SETCURSEL, WPARAM(select), 0);
}

Size SelectedSize() {
    const LRESULT i = SendDlgItemMessageW(g_dialog, IDC_RESOLUTION, CB_GETCURSEL, 0, 0);
    return i >= 0 && size_t(i) < g_listed.size() ? g_listed[size_t(i)] : kDefaultSize;
}

void ShowNote() {
    const Size size = SelectedSize(), desktop = DesktopSize();
    const wchar_t* note = L"F11 in the game switches between window and full screen.";
    if (SelectedMode() == kBorderless) note = L"Borderless always uses the screen's own resolution.";
    else if (SelectedMode() == kWindowed && (size.w >= desktop.w || size.h >= desktop.h))
        note = L"The window will shrink to fit this screen.";
    SetDlgItemTextW(g_dialog, IDC_NOTE, note);
}

void SaveDisplay() {
    WriteSetting(L"Display", kModes[SelectedMode()].name);
    WriteSetting(L"Resolution", std::to_wstring(g_size.w) + L"x" + std::to_wstring(g_size.h));
}

void LoadDisplay() {
    const std::wstring mode = ReadSetting(L"Display");
    int select = kWindowed;
    for (int i = 0; i < int(std::size(kModes)); ++i) {
        SendDlgItemMessageW(g_dialog, IDC_MODE, CB_ADDSTRING, 0, LPARAM(kModes[i].label));
        if (mode == kModes[i].name) select = i;
    }
    SendDlgItemMessageW(g_dialog, IDC_MODE, CB_SETCURSEL, WPARAM(select), 0);
    Size size;
    if (swscanf(ReadSetting(L"Resolution").c_str(), L"%dx%d", &size.w, &size.h) == 2) g_size = size;
    FillResolutions();
    ShowNote();
}

// ---- states ----

void SetState(State state) {
    g_state = state;
    const bool importing = state == State::Importing, idle = state == State::NeedsFile || state == State::Ready;
    EnableWindow(GetDlgItem(g_dialog, IDC_BROWSE), idle);
    EnableWindow(GetDlgItem(g_dialog, IDC_PLAY), state == State::Ready);
    EnableWindow(GetDlgItem(g_dialog, IDC_NAME), state != State::Playing);
    EnableWindow(GetDlgItem(g_dialog, IDC_SERVER), state != State::Playing);
    EnableWindow(GetDlgItem(g_dialog, IDC_SERVER_DEFAULT), state != State::Playing);
    EnableWindow(GetDlgItem(g_dialog, IDC_MODE), state != State::Playing);
    EnableWindow(GetDlgItem(g_dialog, IDC_RESOLUTION), state != State::Playing && SelectedMode() != kBorderless);
    ShowWindow(GetDlgItem(g_dialog, IDC_PROGRESS), importing ? SW_SHOW : SW_HIDE);
    SetDlgItemTextW(g_dialog, IDCANCEL, importing ? L"Cancel" : L"Close");
    if (state == State::Ready) {
        SendMessageW(g_dialog, DM_SETDEFID, IDC_PLAY, 0);
        SendMessageW(g_dialog, WM_NEXTDLGCTL, WPARAM(GetDlgItem(g_dialog, IDC_PLAY)), TRUE);
    }
}

void AskForFile(const std::wstring& why) {
    SetStatus(why + L"Choose your copy of Quarrel for Xbox 360: the zip it came in, or the game file inside it "
                    L"(a long name of letters and numbers, without an extension).");
    SetState(State::NeedsFile);
}

template <typename F>
void RunWorker(F work) {
    if (g_worker.joinable()) g_worker.join();
    g_worker = std::thread(std::move(work));
}

void PostText(UINT message, std::wstring text) {
    auto* p = new std::wstring(std::move(text));
    if (!PostMessageW(g_dialog, message, 0, LPARAM(p))) delete p;
}

imp::ProgressFunction Progress() {
    return [last = -1](double part) mutable {
        const int percent = int(part * 100);
        if (percent != last) PostMessageW(g_dialog, WM_APP_PROGRESS, WPARAM(last = percent), 0);
        return !g_cancel.load();
    };
}

void StartImport(const fs::path& file) {
    const fs::path ffmpeg = g_programFolder / L"tools" / L"ffmpeg.exe";
    std::error_code ec;
    if (!fs::exists(ffmpeg, ec)) {
        SetStatus(L"tools\\ffmpeg.exe is missing. Extract the whole Squabble zip, then start the launcher again.");
        SetState(State::NeedsFile);
        return;
    }
    _wputenv_s(L"SQUABBLE_FFMPEG", ffmpeg.c_str());
    SetDlgItemTextW(g_dialog, IDC_FILE, file.c_str());
    SetStatus(L"Checking the game file...");
    SendDlgItemMessageW(g_dialog, IDC_PROGRESS, PBM_SETPOS, 0, 0);
    g_cancel = false;
    SetState(State::Importing);
    RunWorker([file, assets = g_userFolder / L"assets"] {
        std::string error;
        try {
            if (auto source = imp::OpenGame(file, Progress(), error)) {
                PostText(WM_APP_PHASE, L"The game file is complete and undamaged (version " +
                                           Widen(source->info().version) + L", " +
                                           std::to_wstring(source->files().size()) +
                                           L" files).\nConverting it for Squabble. This takes a minute or two...");
                if (imp::InstallAssets(*source, assets, Progress(), error)) {
                    PostText(WM_APP_IMPORTED, L"");
                    return;
                }
            }
        } catch (const std::exception& e) {
            error = std::string("The import failed: ") + e.what();
        }
        PostText(WM_APP_IMPORTED, Widen(error.empty() ? "The import was cancelled." : error));
    });
}

void CheckInstalled() {
    SetStatus(L"Checking the game data...");
    SetState(State::Checking);
    RunWorker([] {
        const fs::path beside = g_programFolder / L"assets";
        imp::AssetState state = imp::AssetState::Damaged;
        g_assets = g_userFolder / L"assets";
        try {
            if (imp::CheckAssets(beside) == imp::AssetState::Ready) {
                g_assets = beside;
                state = imp::AssetState::Ready;
            } else {
                state = imp::CheckAssets(g_assets);
            }
        } catch (const std::exception&) {
        }
        PostMessageW(g_dialog, WM_APP_CHECKED, WPARAM(state), 0);
    });
}

void OnChecked(imp::AssetState state) {
    const fs::path file = ReadSetting(L"GameFile");
    std::error_code ec;
    SetDlgItemTextW(g_dialog, IDC_FILE, file.c_str());
    switch (state) {
    case imp::AssetState::Ready:
        SetStatus(L"The game data is imported and checked. Ready to play.");
        SetState(State::Ready);
        break;
    case imp::AssetState::Outdated:
        if (!file.empty() && fs::exists(file, ec)) StartImport(file);
        else AskForFile(L"This version of Squabble has to import the game again. ");
        break;
    case imp::AssetState::Damaged:
        AskForFile(L"Some of the imported game data is missing or damaged. ");
        break;
    case imp::AssetState::Missing:
        AskForFile(L"");
        break;
    }
}

void OnImported(const std::wstring& error) {
    if (!error.empty()) {
        // An earlier import still works after a failed or cancelled one.
        const bool usable = imp::CheckAssets(g_assets) == imp::AssetState::Ready;
        SetStatus(usable ? error + L"\nThe game data imported earlier is still there." : error);
        SetState(usable ? State::Ready : State::NeedsFile);
        return;
    }
    g_assets = g_userFolder / L"assets";
    WriteSetting(L"GameFile", TextOf(IDC_FILE));
    SetStatus(L"The game data is imported and checked. Ready to play.");
    SetState(State::Ready);
}

void Browse() {
    std::wstring path(32768, L'\0');
    OPENFILENAMEW open{};
    open.lStructSize = sizeof open;
    open.hwndOwner = g_dialog;
    // The package has no extension, so everything shows by default.
    open.lpstrFilter = L"All files\0*.*\0Zip files\0*.zip\0";
    open.lpstrFile = path.data();
    open.nMaxFile = DWORD(path.size());
    open.lpstrTitle = L"Choose your copy of Quarrel";
    open.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&open)) StartImport(path.c_str());
}

void Play() {
    SaveName();
    SaveServer();
    SaveDisplay();
    const Size size = SelectedSize();
    const fs::path game = g_programFolder / L"squabble.exe", log = g_userFolder / L"squabble.log";
    std::wstring command = L"\"" + game.wstring() + L"\" --display " + kModes[SelectedMode()].name +
                           L" --resolution " + std::to_wstring(size.w) + L"x" + std::to_wstring(size.h) +
                           L" --online-server " + Widen(LoadServer());
    _wputenv_s(L"SQUABBLE_ASSETS", g_assets.c_str());

    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE out = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    if (out != INVALID_HANDLE_VALUE) {
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = si.hStdError = out;
    }
    PROCESS_INFORMATION pi{};
    const BOOL started = CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                        nullptr, g_programFolder.c_str(), &si, &pi);
    const DWORD why = GetLastError();
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!started) {
        SetStatus(why == ERROR_FILE_NOT_FOUND
                      ? std::wstring(L"squabble.exe is missing. Extract the whole Squabble zip, then start the "
                                     L"launcher again.")
                      : L"The game did not start (Windows error " + std::to_wstring(why) + L").");
        return;
    }
    CloseHandle(pi.hThread);
    SetStatus(L"The game is running.");
    g_cancel = false;
    SetState(State::Playing);
    RunWorker([process = pi.hProcess] {
        // Closing the launcher leaves the game running.
        while (WaitForSingleObject(process, 200) == WAIT_TIMEOUT)
            if (g_cancel) break;
        DWORD code = 0;
        GetExitCodeProcess(process, &code);
        CloseHandle(process);
        PostMessageW(g_dialog, WM_APP_GAME_ENDED, code, 0);
    });
}

void OnGameEnded(DWORD code) {
    LoadName();
    if (code == 0) {
        SetStatus(L"The game data is imported and checked. Ready to play.");
    } else {
        wchar_t hex[16];
        swprintf(hex, std::size(hex), L"0x%lX", code);
        SetStatus(std::wstring(L"The game stopped with an error (") + hex + L"). Its messages are in\n" +
                  (g_userFolder / L"squabble.log").wstring());
    }
    SetState(State::Ready);
}

void Close() {
    if (g_state == State::Importing) {  // stops first; the window stays
        g_cancel = true;
        SetStatus(L"Cancelling...");
        EnableWindow(GetDlgItem(g_dialog, IDCANCEL), FALSE);
        return;
    }
    SaveName();
    SaveServer();
    SaveDisplay();
    g_closing = true;
    g_cancel = true;
    EndDialog(g_dialog, 0);
}

INT_PTR CALLBACK DialogProc(HWND dialog, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_INITDIALOG:
        g_dialog = dialog;
        SendMessageW(dialog, WM_SETICON, ICON_BIG, LPARAM(LoadIconW(nullptr, IDI_APPLICATION)));
        LoadDisplay();
        SendDlgItemMessageW(dialog, IDC_NAME, EM_LIMITTEXT, XBJam::kMaxPlayerName, 0);
        SendDlgItemMessageW(dialog, IDC_NAME, EM_SETCUEBANNER, TRUE, LPARAM(L"Player 1"));
        LoadName();
        SendDlgItemMessageW(dialog, IDC_SERVER, EM_LIMITTEXT, 200, 0);
        ShowServer(LoadServer());
        CheckInstalled();
        return TRUE;
    case WM_ACTIVATE:
        // A game that outlived an earlier launcher may have changed the name.
        if (LOWORD(wp) != WA_INACTIVE && TextOf(IDC_NAME) == g_name) LoadName();
        return FALSE;
    case WM_APP_PROGRESS:
        SendDlgItemMessageW(dialog, IDC_PROGRESS, PBM_SETPOS, wp, 0);
        return TRUE;
    case WM_APP_PHASE:
    case WM_APP_IMPORTED: {
        const std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(lp));
        if (message == WM_APP_PHASE) {
            if (!g_cancel) SetStatus(*text);
        } else {
            EnableWindow(GetDlgItem(dialog, IDCANCEL), TRUE);
            OnImported(*text);
        }
        return TRUE;
    }
    case WM_APP_CHECKED:
        OnChecked(static_cast<imp::AssetState>(wp));
        return TRUE;
    case WM_APP_GAME_ENDED:
        if (!g_closing) OnGameEnded(DWORD(wp));
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BROWSE: Browse(); return TRUE;
        case IDC_PLAY: Play(); return TRUE;
        case IDCANCEL: Close(); return TRUE;
        case IDC_NAME:
            if (HIWORD(wp) == EN_KILLFOCUS) SaveName();
            return TRUE;
        case IDC_SERVER:
            if (HIWORD(wp) == EN_KILLFOCUS) SaveServer();
            return TRUE;
        case IDC_SERVER_DEFAULT:
            ShowServer(XBJam::kDefaultServer);
            SaveServer();
            return TRUE;
        case IDC_MODE:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                FillResolutions();
                ShowNote();
                EnableWindow(GetDlgItem(dialog, IDC_RESOLUTION), SelectedMode() != kBorderless);
            }
            return TRUE;
        case IDC_RESOLUTION:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                g_size = SelectedSize();
                ShowNote();
            }
            return TRUE;
        }
        break;
    }
    return FALSE;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    // Two launchers would write the same folder.
    CreateMutexW(nullptr, FALSE, L"SquabbleLauncher");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(nullptr, kTitle)) SetForegroundWindow(other);
        return 0;
    }
    std::wstring self(32768, L'\0');
    self.resize(GetModuleFileNameW(nullptr, self.data(), DWORD(self.size())));
    g_programFolder = fs::path(self).parent_path();
    g_userFolder = fs::path(Widen(platform::PrefPath()));

    const INITCOMMONCONTROLSEX controls{sizeof controls, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_LAUNCHER), nullptr, DialogProc, 0);
    if (g_worker.joinable()) g_worker.join();
    return 0;
}
