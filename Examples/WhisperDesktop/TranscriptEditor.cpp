#include "stdafx.h"
#include "TranscriptEditor.h"
#include "Win11Chrome.h"
#include "OutputPath.h"
#include <WebView2.h>
#include <wrl.h>
#include <ShlObj.h>
#include <objbase.h>
#include <memory>
#include <thread>
#include <new>
#pragma comment(lib, "Shell32.lib")
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace
{
    constexpr UINT WM_TRANSCRIPT_SAVE = WM_APP + 0x51;
    constexpr UINT WM_TRANSCRIPT_CANCEL = WM_APP + 0x52;
    constexpr UINT WM_TRANSCRIPT_CLOSE_REPLY = WM_APP + 0x55;
    constexpr UINT WM_TRANSCRIPT_ERROR = WM_APP + 0x53;
    constexpr UINT WM_TRANSCRIPT_SAVE_STRUCTURE = WM_APP + 0x54;

    struct WebViewSession
    {
        HWND hwnd = nullptr;
        bool closing = false;
        ComPtr<ICoreWebView2Controller> controller;
        ComPtr<ICoreWebView2> webView;
        EventRegistrationToken messageToken{};
        EventRegistrationToken navigationToken{};
        EventRegistrationToken navigationStartingToken{};
        EventRegistrationToken acceleratorToken{};
        bool messageRegistered = false;
        bool navigationRegistered = false;
        bool navigationStartingRegistered = false;
        bool acceleratorRegistered = false;
        bool initialNavigationPending = true;
        std::wstring html;
        std::wstring loadMessage;
        std::wstring flagsMessage;
        std::wstring terminologyMessage;
        std::wstring silenceMessage;
        std::wstring audioFolder;      // staging folder (never the user's media folder, UI-04)
        std::wstring audioFileName;
        bool audioStaged = false;      // audioFolder is our private stage to remove on close
        bool audioReady = false;
    };

    std::wstring ToWide(const std::string& text)
    {
        if (text.empty()) return {};
        const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
            (int)text.size(), nullptr, 0);
        if (n <= 0) return {};
        std::wstring out((size_t)n, L'\0');
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
            (int)text.size(), out.data(), n)) return {};
        return out;
    }

    std::string ToUtf8(const std::wstring& text)
    {
        if (text.empty()) return {};
        const int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
            (int)text.size(), nullptr, 0, nullptr, nullptr);
        if (n <= 0) return {};
        std::string out((size_t)n, '\0');
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
            (int)text.size(), out.data(), n, nullptr, nullptr)) return {};
        return out;
    }

    std::wstring FormatName(WhisperDesktop::Refinement::Format format)
    {
        using WhisperDesktop::Refinement::Format;
        return format == Format::Srt ? L"srt" : format == Format::Vtt ? L"vtt" : L"txt";
    }

    std::wstring LoadHtml()
    {
        HINSTANCE instance = GetModuleHandleW(nullptr);
        HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(IDR_TRANSCRIPT_EDITOR), RT_RCDATA);
        if (!res) return {};
        DWORD size = SizeofResource(instance, res);
        if (!size || size > 1024 * 1024) return {};
        HGLOBAL data = LoadResource(instance, res);
        const char* raw = data ? static_cast<const char*>(LockResource(data)) : nullptr;
        if (!raw) return {};
        int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw, (int)size, nullptr, 0);
        if (count <= 0) return {};
        std::wstring html((size_t)count, L'\0');
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw, (int)size, html.data(), count))
            return {};
        return html;
    }

    std::wstring UserDataFolder()
    {
        PWSTR local = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &local)) || !local)
            return {};
        std::wstring folder(local);
        CoTaskMemFree(local);
        folder += L"\\WhisperDesktop\\WebView2";
        int rc = SHCreateDirectoryExW(nullptr, folder.c_str(), nullptr);
        if (rc != ERROR_SUCCESS && rc != ERROR_ALREADY_EXISTS && rc != ERROR_FILE_EXISTS)
            return {};
        return folder;
    }

    std::wstring GlossaryPath()
    {
        PWSTR local = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &local)) || !local)
            return {};
        std::wstring folder(local);
        CoTaskMemFree(local);
        folder += L"\\WhisperDesktop";
        SHCreateDirectoryExW(nullptr, folder.c_str(), nullptr);
        return folder + L"\\TranscriptEditorGlossary.txt";
    }

    std::wstring ReadGlossaryText(bool& readOk)
    {
        readOk = true;
        const std::wstring path = GlossaryPath();
        if (path.empty()) { readOk = false; return {}; }
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return {};
            readOk = false;
            return {};
        }
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 1024 * 1024)
        {
            CloseHandle(file);
            readOk = false;
            return {};
        }
        std::string bytes(static_cast<std::size_t>(size.QuadPart), '\0');
        std::size_t offset = 0;
        while (offset < bytes.size())
        {
            DWORD read = 0;
            const DWORD wanted = static_cast<DWORD>(std::min<std::size_t>(bytes.size() - offset, 64 * 1024));
            if (!ReadFile(file, bytes.data() + offset, wanted, &read, nullptr) || read == 0)
            {
                CloseHandle(file);
                readOk = false;
                return {};
            }
            offset += read;
        }
        CloseHandle(file);
        if (bytes.size() >= 2 &&
            static_cast<unsigned char>(bytes[0]) == 0xFF &&
            static_cast<unsigned char>(bytes[1]) == 0xFE)
        {
            const std::size_t count = bytes.size() - 2;
            if ((count & 1u) != 0) { readOk = false; return {}; }
            std::wstring result(count / 2, L'\0');
            if (count) memcpy(result.data(), bytes.data() + 2, count);
            return result;
        }
        if (bytes.size() >= 2 &&
            static_cast<unsigned char>(bytes[0]) == 0xFE &&
            static_cast<unsigned char>(bytes[1]) == 0xFF)
        {
            const std::size_t count = bytes.size() - 2;
            if ((count & 1u) != 0) { readOk = false; return {}; }
            std::wstring result(count / 2, L'\0');
            for (std::size_t i = 0; i < result.size(); ++i)
                result[i] = static_cast<wchar_t>(
                    (static_cast<unsigned char>(bytes[2 + i * 2]) << 8) |
                    static_cast<unsigned char>(bytes[3 + i * 2]));
            return result;
        }
        if (bytes.size() >= 3 &&
            static_cast<unsigned char>(bytes[0]) == 0xEF &&
            static_cast<unsigned char>(bytes[1]) == 0xBB &&
            static_cast<unsigned char>(bytes[2]) == 0xBF)
            bytes.erase(0, 3);
        if (bytes.empty()) return {};
        std::wstring result = ToWide(bytes);
        if (result.empty()) readOk = false;
        return result;
    }

    bool WriteAtomicReplaceWithBackup(const std::wstring& destination, const std::string& bytes); // defined below

    bool WriteGlossaryText(const std::wstring& text)
    {
        const std::wstring path = GlossaryPath();
        if (path.empty()) return false;
        const std::string utf8 = ToUtf8(text);
        if (!text.empty() && utf8.empty()) return false;
        return WriteAtomicReplaceWithBackup(path, utf8);
    }

    bool WriteTempSibling(const std::wstring& destination, const std::string& bytes, std::wstring& tempPath)
    {
        for (unsigned attempt = 0; attempt < 100; ++attempt)
        {
            std::wstring temp = destination + L".tmp." + std::to_wstring(GetCurrentProcessId());
            if (attempt) temp += L"." + std::to_wstring(attempt);
            HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) continue;
            DWORD written = 0;
            bool ok = bytes.empty() ||
                (WriteFile(file, bytes.data(), (DWORD)bytes.size(), &written, nullptr) && written == bytes.size());
            if (ok) ok = FlushFileBuffers(file) != FALSE;
            CloseHandle(file);
            if (!ok) { DeleteFileW(temp.c_str()); return false; }
            tempPath = temp;
            return true;
        }
        return false;
    }

    // "Replace original": atomically overwrite the destination file.
    bool WriteAtomicReplace(const std::wstring& destination, const std::string& bytes)
    {
        std::wstring temp;
        if (!WriteTempSibling(destination, bytes, temp)) return false;
        if (MoveFileExW(temp.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        DeleteFileW(temp.c_str());
        return false;
    }

    bool WriteAtomicReplaceWithBackup(const std::wstring& destination, const std::string& bytes)
    {
        std::wstring temp;
        if (!WriteTempSibling(destination, bytes, temp)) return false;
        const DWORD attributes = GetFileAttributesW(destination.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES)
        {
            if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                DeleteFileW(temp.c_str());
                return false;
            }
            const std::wstring backup = destination + L".bak";
            if (ReplaceFileW(destination.c_str(), temp.c_str(), backup.c_str(),
                REPLACEFILE_WRITE_THROUGH, nullptr, nullptr))
                return true;
            DeleteFileW(temp.c_str());
            return false;
        }
        const DWORD error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
        {
            DeleteFileW(temp.c_str());
            return false;
        }
        if (MoveFileExW(temp.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH))
            return true;
        DeleteFileW(temp.c_str());
        return false;
    }

    // "Save refined copy": never overwrite an existing file. Tries the
    // requested name first, then numbered variants (same naming as the
    // caller-side writer this replaces), requiring the audit sidecar slot
    // to be free as well.
    bool WriteAtomicUnused(const std::wstring& requested, const std::string& bytes, std::wstring& savedPath)
    {
        std::wstring temp;
        if (!WriteTempSibling(requested, bytes, temp)) return false;
        auto exists = [](const std::wstring& path)
        {
            return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
        };
        for (unsigned n = 0; n < 100; ++n)
        {
            const std::wstring candidate = n == 0 ? requested : WhisperDesktop::withNumberedSuffix(requested, n);
            if (exists(candidate) || exists(candidate + L".audit.txt")) continue;
            if (MoveFileExW(temp.c_str(), candidate.c_str(), MOVEFILE_WRITE_THROUGH))
            {
                savedPath = candidate;
                return true;
            }
            const DWORD error = GetLastError();
            if (error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS) break;
        }
        DeleteFileW(temp.c_str());
        return false;
    }

    void PostText(const std::shared_ptr<WebViewSession>& s, UINT msg, std::wstring value)
    {
        if (!s || s->closing || !IsWindow(s->hwnd)) return;
        auto* p = new(std::nothrow) std::wstring(std::move(value));
        if (p && !PostMessageW(s->hwnd, msg, 0, (LPARAM)p)) delete p;
    }
    void PostSimple(const std::shared_ptr<WebViewSession>& s, UINT msg)
    {
        if (s && !s->closing && IsWindow(s->hwnd)) PostMessageW(s->hwnd, msg, 0, 0);
    }

    std::wstring JoinFolderName( const std::wstring& folder, const std::wstring& name )
    {
        if (folder.empty()) return name;
        const wchar_t last = folder.back();
        if (last == L'\\' || last == L'/') return folder + name;
        return folder + L"\\" + name;
    }

    std::wstring NewGuidText()
    {
        GUID guid{};
        if (FAILED(CoCreateGuid(&guid))) return {};
        wchar_t text[40] = {};
        if (StringFromGUID2(guid, text, (int)_countof(text)) <= 0) return {};
        return text;
    }

    std::wstring CreateGuidFolder( const std::wstring& parent, const std::wstring& prefix )
    {
        if (parent.empty()) return {};
        const std::wstring guid = NewGuidText();
        if (guid.empty()) return {};
        const std::wstring folder = JoinFolderName(parent, prefix + guid);
        return CreateDirectoryW(folder.c_str(), nullptr) ? folder : std::wstring();
    }

    bool RemoveEditorAudioStage( const std::wstring& folder, const std::wstring& fileName )
    {
        if (folder.empty()) return false;
        if (!fileName.empty()) DeleteFileW(JoinFolderName(folder, fileName).c_str());
        return RemoveDirectoryW(folder.c_str()) != FALSE;
    }

    // UI-04: expose only the one media file to the page. Stage a hard link
    // (instant, no data copy) in a private GUID folder - %TEMP% first, then
    // beside the source (same volume) - and only fall back to a real copy.
    // The user's media folder itself is never mapped as a virtual host.
    std::wstring StageEditorAudio( const std::wstring& sourcePath, const std::wstring& fileName )
    {
        if (sourcePath.empty() || fileName.empty()) return {};
        const DWORD attrs = GetFileAttributesW(sourcePath.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) return {};

        wchar_t tempPath[32768] = {};
        const DWORD tempLen = GetTempPathW((DWORD)_countof(tempPath), tempPath);
        if (tempLen == 0 || tempLen >= _countof(tempPath)) return {};

        // Audio preview must never copy a multi-gigabyte source file on the
        // editor startup path. Use an instant private temp hard link only;
        // if the source volume does not support hard links, editing remains
        // available and cue playback is simply disabled.
        const std::wstring folder = CreateGuidFolder(std::wstring(tempPath, tempLen), L"WhisperDesktopEditorAudio-");
        if (folder.empty()) return {};
        const std::wstring dest = JoinFolderName(folder, fileName);
        if (CreateHardLinkW(dest.c_str(), sourcePath.c_str(), nullptr)) return folder;
        RemoveEditorAudioStage(folder, fileName);
        return {};
    }

    class TranscriptEditorDlg : public CDialogImpl<TranscriptEditorDlg>
    {
        const std::string& baseline;
        WhisperDesktop::Refinement::Format format;
        std::wstring copyDest;
        std::wstring replaceDest;
        std::string output;
        std::wstring savedTo;
        bool savedOnce = false;
        int closeReply_ = -1;
        bool queryingClose_ = false;
        bool replaced = false;
        std::wstring flagsMessage;
        std::wstring terminologyMessage;
        std::wstring silenceMessage;
        std::wstring audioPath_;
        std::wstring audioFileName_;
        std::shared_ptr<WebViewSession> session;

        void StartWebView()
        {
            session = std::make_shared<WebViewSession>();
            session->hwnd = m_hWnd;
            session->html = LoadHtml();
            const auto body = ToWide(baseline);
            if (session->html.empty() || (body.empty() && !baseline.empty()))
            {
                MessageBoxW(L"The embedded transcript editor could not be loaded.", L"Transcript editor", MB_OK | MB_ICONERROR);
                EndDialog(IDCANCEL); return;
            }
            session->loadMessage = L"LOAD\n" + FormatName(format) + L"\n" + body;
            session->flagsMessage = flagsMessage;
            session->terminologyMessage = terminologyMessage;
            session->silenceMessage = silenceMessage;
            session->audioFolder = StageEditorAudio(audioPath_, audioFileName_);
            session->audioStaged = !session->audioFolder.empty();
            session->audioFileName = audioFileName_;
            const auto folder = UserDataFolder();
            if (folder.empty())
            {
                MessageBoxW(L"WhisperDesktop could not create its local WebView2 data folder.", L"Transcript editor", MB_OK | MB_ICONERROR);
                EndDialog(IDCANCEL); return;
            }

            std::weak_ptr<WebViewSession> weak = session;
            HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, folder.c_str(), nullptr,
                Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                    [weak](HRESULT result, ICoreWebView2Environment* env) -> HRESULT
                    {
                        auto s = weak.lock();
                        if (!s || s->closing) return S_OK;
                        if (FAILED(result) || !env)
                        {
                            PostText(s, WM_TRANSCRIPT_ERROR, L"WebView2 could not initialize. The runtime may be missing or outdated, or another editor instance may already be using its user-data folder. Close other editor instances and retry.");
                            return S_OK;
                        }
                        return env->CreateCoreWebView2Controller(s->hwnd,
                            Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                                [weak](HRESULT cr, ICoreWebView2Controller* ctrl) -> HRESULT
                                {
                                    auto st = weak.lock();
                                    if (!st || st->closing) { if (ctrl) ctrl->Close(); return S_OK; }
                                    if (FAILED(cr) || !ctrl)
                                    {
                                        PostText(st, WM_TRANSCRIPT_ERROR, L"The embedded browser control could not be created.");
                                        return S_OK;
                                    }
                                    st->controller = ctrl;
                                    HRESULT hr = ctrl->get_CoreWebView2(&st->webView);
                                    if (FAILED(hr) || !st->webView)
                                    {
                                        PostText(st, WM_TRANSCRIPT_ERROR, L"The embedded browser did not provide a page surface.");
                                        return S_OK;
                                    }
                                    RECT bounds{}; ::GetClientRect(st->hwnd, &bounds);
                                    ctrl->put_Bounds(bounds); ctrl->put_IsVisible(TRUE);
                                    ComPtr<ICoreWebView2Settings> settings;
                                    if (SUCCEEDED(st->webView->get_Settings(&settings)) && settings)
                                    {
                                        settings->put_AreDefaultContextMenusEnabled(FALSE);
                                        settings->put_AreDevToolsEnabled(FALSE);
                                        settings->put_IsZoomControlEnabled(TRUE);
                                        // Ctrl+P etc. must not open Chromium UI over the
                                        // editor page; the AcceleratorKeyPressed handler
                                        // below still blocks reload keys (UI sugg. 6).
                                        ComPtr<ICoreWebView2Settings3> settings3;
                                        if (SUCCEEDED(settings->QueryInterface(IID_PPV_ARGS(&settings3))) && settings3)
                                            settings3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
                                    }
                                    hr = st->webView->add_WebMessageReceived(
                                        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                            [weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT
                                            {
                                                auto cur = weak.lock();
                                                if (!cur || cur->closing) return S_OK;
                                                LPWSTR raw = nullptr;
                                                if (FAILED(args->TryGetWebMessageAsString(&raw)) || !raw) return S_OK;
                                                std::wstring msg(raw); CoTaskMemFree(raw);
                                                if (msg.rfind(L"SAVE_STRUCTURE\n",0)==0) PostText(cur,WM_TRANSCRIPT_SAVE_STRUCTURE,msg.substr(15));
                                                else if (msg.rfind(L"SAVE\n",0)==0) PostText(cur,WM_TRANSCRIPT_SAVE,msg.substr(5));
                                                else if (msg.rfind(L"GLOSSARY_SAVE\n",0)==0)
                                                {
                                                    const bool saved = WriteGlossaryText(msg.substr(14));
                                                    if (cur->webView)
                                                        cur->webView->PostWebMessageAsString(saved ? L"GLOSSARY_SAVE_OK" : L"GLOSSARY_SAVE_ERROR");
                                                }
                                                else if (msg==L"GLOSSARY_REQUEST")
                                                {
                                                    bool readOk = false;
                                                    const std::wstring glossary = ReadGlossaryText(readOk);
                                                    if (cur->webView)
                                                    {
                                                        const std::wstring response = readOk
                                                            ? std::wstring(L"GLOSSARY\n") + glossary
                                                            : std::wstring(L"GLOSSARY_ERROR");
                                                        cur->webView->PostWebMessageAsString(response.c_str());
                                                    }
                                                }
                                                else if (msg==L"CANCEL") PostText(cur,WM_TRANSCRIPT_CANCEL,L"1");
                                                else if (msg.rfind(L"CANCEL_WHEN_CLEAN\n",0)==0) PostText(cur,WM_TRANSCRIPT_CANCEL,msg.substr(18));
                                                else if (msg.rfind(L"CLOSE_OK\n",0)==0) PostText(cur,WM_TRANSCRIPT_CLOSE_REPLY,msg.substr(9));
                                                return S_OK;
                                            }).Get(), &st->messageToken);
                                    if (FAILED(hr))
                                    {
                                        PostText(st, WM_TRANSCRIPT_ERROR, L"Could not connect the editor buttons to WhisperDesktop.");
                                        return S_OK;
                                    }
                                    st->messageRegistered = true;
                                    hr = st->webView->add_NavigationCompleted(
                                        Callback<ICoreWebView2NavigationCompletedEventHandler>(
                                            [weak](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT
                                            {
                                                auto cur = weak.lock();
                                                if (!cur || cur->closing) return S_OK;
                                                cur->initialNavigationPending = false;
                                                BOOL ok = FALSE;
                                                if (FAILED(args->get_IsSuccess(&ok)) || !ok)
                                                {
                                                    PostText(cur,WM_TRANSCRIPT_ERROR,L"The embedded transcript editor page failed to load.");
                                                    return S_OK;
                                                }
                                                if (cur->webView)
                                                {
                                                    cur->webView->PostWebMessageAsString(cur->loadMessage.c_str());
                                                    if (!cur->flagsMessage.empty()) cur->webView->PostWebMessageAsString(cur->flagsMessage.c_str());
                                                    if (!cur->terminologyMessage.empty()) cur->webView->PostWebMessageAsString(cur->terminologyMessage.c_str());
                                                    if (!cur->silenceMessage.empty()) cur->webView->PostWebMessageAsString(cur->silenceMessage.c_str());
                                                    if (cur->audioReady) cur->webView->PostWebMessageAsString((L"AUDIO\n" + cur->audioFileName).c_str());
                                                }
                                                return S_OK;
                                            }).Get(), &st->navigationToken);
                                    if (FAILED(hr))
                                    {
                                        PostText(st, WM_TRANSCRIPT_ERROR, L"Could not initialize the transcript editor page.");
                                        return S_OK;
                                    }
                                    st->navigationRegistered = true;
                                    hr = st->webView->add_NavigationStarting(
                                        Callback<ICoreWebView2NavigationStartingEventHandler>(
                                            [weak](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT
                                            {
                                                auto cur = weak.lock();
                                                if (!cur || cur->closing) return S_OK;
                                                // The editor page is loaded exactly once (NavigateToString).
                                                // Any later navigation (F5/Ctrl+R reload, a file dropped
                                                // onto the window, a link) would reinitialize the page and
                                                // silently discard unsaved edits, so cancel every navigation once the
                                                // first page load has completed (audit2 H3).
                                                if (cur->initialNavigationPending) return S_OK;
                                                return args->put_Cancel(TRUE);
                                            }).Get(), &st->navigationStartingToken);
                                    if (FAILED(hr))
                                    {
                                        PostText(st, WM_TRANSCRIPT_ERROR, L"Could not protect the transcript editor page from accidental reloads.");
                                        return S_OK;
                                    }
                                    st->navigationStartingRegistered = true;
                                    hr = st->controller->add_AcceleratorKeyPressed(
                                        Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>(
                                            [weak](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* args) -> HRESULT
                                            {
                                                auto cur = weak.lock();
                                                if (!cur || cur->closing) return S_OK;
                                                UINT vk = 0;
                                                COREWEBVIEW2_KEY_EVENT_KIND kind = COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN;
                                                if (FAILED(args->get_VirtualKey(&vk)) || FAILED(args->get_KeyEventKind(&kind))) return S_OK;
                                                if (kind != COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN && kind != COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN) return S_OK;
                                                // Reload keys would discard unsaved edits; block them here
                                                // as a second line of defence behind NavigationStarting.
                                                // (COREWEBVIEW2_PHYSICAL_KEY_STATUS carries no modifier
                                                // state, so ask the thread's keyboard state directly.)
                                                const bool ctrlDown = 0 != (GetKeyState(VK_CONTROL) & 0x8000);
                                                if (vk == VK_F5 || (vk == 'R' && ctrlDown)) return args->put_Handled(TRUE);
                                                return S_OK;
                                            }).Get(), &st->acceleratorToken);
                                    if (FAILED(hr))
                                    {
                                        PostText(st, WM_TRANSCRIPT_ERROR, L"Could not block editor reload keys.");
                                        return S_OK;
                                    }
                                    st->acceleratorRegistered = true;
                                    // Cue audio (UI/UX round): map the private staging
                                    // folder (only this media file, UI-04) to a virtual
                                    // host so the page can play cue spans via
                                    // <audio>. SetVirtualHostNameToFolderMapping is declared
                                    // on ICoreWebView2_3 (not the base ICoreWebView2, and not
                                    // on the environment), so QI first; AUDIO is posted to
                                    // the page on NavigationCompleted when this succeeds.
                                    if (!st->audioFolder.empty())
                                    {
                                        ComPtr<ICoreWebView2_3> webView3;
                                        if (SUCCEEDED(st->webView->QueryInterface(IID_PPV_ARGS(&webView3))) && webView3)
                                            st->audioReady = SUCCEEDED(webView3->SetVirtualHostNameToFolderMapping(L"whispermedia.local", st->audioFolder.c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW));
                                    }
                                    return st->webView->NavigateToString(st->html.c_str());
                                }).Get());
                    }).Get());
            if (FAILED(hr)) PostText(session, WM_TRANSCRIPT_ERROR, L"Microsoft Edge WebView2 Runtime is unavailable on this computer.");
        }

        void CloseWebView()
        {
            if (!session) return;
            session->closing = true;
            if (session->webView)
            {
                if (session->messageRegistered) session->webView->remove_WebMessageReceived(session->messageToken);
                if (session->navigationRegistered) session->webView->remove_NavigationCompleted(session->navigationToken);
                if (session->navigationStartingRegistered) session->webView->remove_NavigationStarting(session->navigationStartingToken);
            }
            if (session->controller && session->acceleratorRegistered) session->controller->remove_AcceleratorKeyPressed(session->acceleratorToken);
            if (session->controller) session->controller->Close();
            session->webView.Reset(); session->controller.Reset();
            if (session->audioStaged) RemoveEditorAudioStage(session->audioFolder, session->audioFileName);
            session.reset();
        }

        void ResizeWebView()
        {
            if (!session || !session->controller) return;
            RECT r{}; ::GetClientRect(m_hWnd, &r); session->controller->put_Bounds(r);
        }

    public:
        static constexpr UINT IDD = IDD_TRANSCRIPT_EDITOR;
        TranscriptEditorDlg(const TranscriptEditorRequest& request)
            : baseline(request.initialText), format(request.format),
              copyDest(request.refinedCopyPath), replaceDest(request.sourcePath)
        {
            audioPath_ = request.audioPath;
            {
                const size_t slash = audioPath_.find_last_of(L"\\/");
                if (slash != std::wstring::npos && slash + 1 < audioPath_.size())
                    audioFileName_ = audioPath_.substr(slash + 1);
            }
            if (!request.terminologyPayload.empty())
                terminologyMessage = L"TERMINOLOGY\n" + request.terminologyPayload;
            if (!request.silencePayload.empty())
                silenceMessage = L"SILENCE_POINTS\n" + request.silencePayload;
            flagsMessage = L"FLAGS\n" + std::wstring(copyDest.empty() ? L"0" : L"1") +
                L"," + std::wstring(replaceDest.empty() ? L"0" : L"1");
        }
        ~TranscriptEditorDlg() { CloseWebView(); }
        const std::string& EditedText() const noexcept { return output; }
        const std::wstring& SavedPath() const noexcept { return savedTo; }
        bool SavedOnce() const noexcept { return savedOnce; }
        bool ReplacedOriginal() const noexcept { return replaced; }

        BEGIN_MSG_MAP(TranscriptEditorDlg)
            MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
            MESSAGE_HANDLER(WM_SIZE, OnSize)
            MESSAGE_HANDLER(WM_GETMINMAXINFO, OnGetMinMaxInfo)
            MESSAGE_HANDLER(WM_TRANSCRIPT_SAVE, OnSave)
            MESSAGE_HANDLER(WM_TRANSCRIPT_SAVE_STRUCTURE, OnSaveStructure)
            MESSAGE_HANDLER(WM_TRANSCRIPT_CANCEL, OnCancelHost)
            MESSAGE_HANDLER(WM_TRANSCRIPT_CLOSE_REPLY, OnCloseReply)
            MESSAGE_HANDLER(WM_TRANSCRIPT_ERROR, OnError)
            MESSAGE_HANDLER(WM_CLOSE, OnClose)
            COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
        END_MSG_MAP()

        LRESULT OnGetMinMaxInfo(UINT, WPARAM, LPARAM lParam, BOOL& handled)
        {
            handled = TRUE;
            MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize.x = 560;
            info->ptMinTrackSize.y = 420;
            return 0;
        }

        LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL& handled)
        {
            WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
            handled = TRUE; SetWindowTextW(L"Review and edit transcript");
            // ApplyWindows11Chrome already fitted the window into the monitor
            // work area (audit F12); the WebView follows client resizes.
            StartWebView(); return TRUE;
        }
        LRESULT OnSize(UINT, WPARAM, LPARAM, BOOL&) { ResizeWebView(); return 0; }
        LRESULT OnSave(UINT, WPARAM, LPARAM payload, BOOL&)
        {
            return HandleSave(payload, false);
        }
        LRESULT OnSaveStructure(UINT, WPARAM, LPARAM payload, BOOL&)
        {
            return HandleSave(payload, true);
        }
        LRESULT HandleSave(LPARAM payload, bool regenerated)
        {
            std::unique_ptr<std::wstring> message(reinterpret_cast<std::wstring*>(payload));
            if (!message) return 0;
            // Payload: "copy\n<content>" or "replace\n<content>".
            bool replace = false;
            std::wstring content = *message;
            std::wstring updatePath;
            const size_t nl = content.find(L'\n');
            if (nl != std::wstring::npos)
            {
                const std::wstring mode = content.substr(0, nl);
                if (mode == L"replace" || mode == L"copy")
                {
                    replace = mode == L"replace";
                    content = content.substr(nl + 1);
                }
                else if (mode == L"copy-update")
                {
                    content = content.substr(nl + 1);
                    const size_t nl2 = content.find(L'\n');
                    if (nl2 != std::wstring::npos)
                    {
                        updatePath = content.substr(0, nl2);
                        content = content.substr(nl2 + 1);
                    }
                }
            }
            const std::string candidate = ToUtf8(content);
            if (candidate.empty() || candidate.size() > 4 * 1024 * 1024)
            {
                MessageBoxW(L"The edited transcript is empty or exceeds the 4 MiB safety limit.", L"Transcript editor", MB_OK | MB_ICONWARNING);
                return 0;
            }
            uint64_t firstBadCue = 0;
            const bool valid = regenerated
                ? WhisperDesktop::Refinement::validRegeneratedTiming(candidate, format,
                    WhisperDesktop::Refinement::countTimingViolations(baseline, format), &firstBadCue)
                : WhisperDesktop::Refinement::sameSubtitleTiming(baseline, candidate, format);
            if (!valid)
            {
                std::wstring message = regenerated
                    ? L"The regenerated cue timings are invalid"
                    : L"Cue numbering or timestamps differ from the loaded file";
                if (regenerated && firstBadCue > 0)
                    message += L" (first problem at cue " + std::to_wstring(firstBadCue) + L")";
                message += L". Reset edits and try again.";
                MessageBoxW(message.c_str(), L"Subtitle structure changed", MB_OK | MB_ICONWARNING);
                return 0;
            }
            const std::wstring& destination = replace ? replaceDest : copyDest;
            if (destination.empty())
            {
                MessageBoxW(replace
                    ? L"There is no original file to overwrite."
                    : L"No copy destination was provided.", L"Transcript editor", MB_OK | MB_ICONWARNING);
                return 0;
            }
            bool written = false;
            std::wstring writtenTo;
            // Ctrl+S after a first save updates that same copy (UX round): only an
            // existing path inside the refined-copy folder itself may be rewritten.
            bool useUpdate = false;
            if (!replace && !updatePath.empty())
            {
                const auto parentOf = [](const std::wstring& p) {
                    const size_t slash = p.find_last_of(L"\\/");
                    return slash == std::wstring::npos ? std::wstring() : p.substr(0, slash);
                };
                useUpdate = parentOf(updatePath) == parentOf(copyDest) &&
                    GetFileAttributesW(updatePath.c_str()) != INVALID_FILE_ATTRIBUTES;
            }
            if (replace)
            {
                written = WriteAtomicReplace(destination, candidate);
                if (written) writtenTo = destination;
            }
            else if (useUpdate)
            {
                written = WriteAtomicReplace(updatePath, candidate);
                if (written) writtenTo = updatePath;
            }
            else
                written = WriteAtomicUnused(destination, candidate, writtenTo);
            if (!written)
            {
                MessageBoxW(L"WhisperDesktop could not write the file safely. Check that the folder is writable and the file is not locked.", L"Transcript editor", MB_OK | MB_ICONERROR);
                return 0;
            }
            output = candidate;
            savedOnce = true;
            replaced = replace;
            savedTo = writtenTo;
            if (session && session->webView && !session->closing)
            {
                const std::wstring status = L"STATUS\nSaved " +
                    std::wstring(replace ? L"original file: " : L"copy: ") + writtenTo;
                session->webView->PostWebMessageAsString(status.c_str());
            }
            return 0; // stay open: the status line confirms the save
        }
        bool ConfirmDiscard()
        {
            return MessageBoxW(L"Discard unsaved edits made since the last save?", L"Transcript editor", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
        }
        // Ask the page whether it holds unsaved edits, pumping messages until it
        // answers (or a short timeout treats it as dirty - the safe default).
        bool QueryPageDirty()
        {
            if (queryingClose_ || !session || !session->webView || session->closing) return true;
            queryingClose_ = true;
            closeReply_ = -1;
            session->webView->PostWebMessageAsString(L"QUERY_CLOSE");
            const DWORD started = GetTickCount();
            MSG message;
            while (closeReply_ < 0 && GetTickCount() - started < 1500)
            {
                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
                {
                    if (message.message == WM_QUIT) { closeReply_ = 1; break; }
                    TranslateMessage(&message);
                    DispatchMessageW(&message);
                }
                if (closeReply_ < 0) Sleep(5);
            }
            queryingClose_ = false;
            return closeReply_ != 0;
        }
        LRESULT OnCloseReply(UINT, WPARAM, LPARAM payload, BOOL&)
        {
            std::unique_ptr<std::wstring> message(reinterpret_cast<std::wstring*>(payload));
            if (message) closeReply_ = (*message == L"1") ? 1 : 0;
            return 0;
        }
        LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&)
        {
            if (queryingClose_) return 0;
            if (QueryPageDirty() && !ConfirmDiscard()) return 0;
            EndDialog(savedOnce ? IDOK : IDCANCEL);
            return 0;
        }
        LRESULT OnCancelHost(UINT, WPARAM, LPARAM payload, BOOL&)
        {
            std::unique_ptr<std::wstring> message(reinterpret_cast<std::wstring*>(payload));
            const bool dirty = !message || *message != L"0";
            if (!dirty || ConfirmDiscard()) EndDialog(savedOnce ? IDOK : IDCANCEL);
            return 0;
        }
        LRESULT OnError(UINT, WPARAM, LPARAM payload, BOOL&)
        {
            std::unique_ptr<std::wstring> message(reinterpret_cast<std::wstring*>(payload));
            if (message) MessageBoxW(message->c_str(), L"Transcript editor", MB_OK | MB_ICONERROR);
            EndDialog(IDCANCEL); return 0;
        }
        LRESULT OnCancel(UINT, INT, HWND, BOOL&)
        {
            if (queryingClose_) return 0;
            if (QueryPageDirty() && !ConfirmDiscard()) return 0;
            EndDialog(savedOnce ? IDOK : IDCANCEL);
            return 0;
        }
    };
}

HRESULT showTranscriptEditor(HWND owner, const TranscriptEditorRequest& request, TranscriptEditorResult& result)
{
    result = TranscriptEditorResult();
    HRESULT exitCode = S_FALSE;
    std::wstring error;
    HANDLE completed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!completed)
        return HRESULT_FROM_WIN32(GetLastError());

    try
    {
        // Keep the main MTA UI thread pumping while WebView2 runs on its
        // dedicated STA. The owner remains disabled, but the desktop no longer
        // becomes a ghost window while the editor is open or staging audio.
        std::thread worker([&]()
        {
            struct SignalOnExit
            {
                HANDLE event;
                ~SignalOnExit() { if (event) SetEvent(event); }
            } signal{ completed };

            HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (FAILED(co))
            {
                exitCode = co;
                error = L"Could not initialize the editor's single-threaded COM apartment.";
                return;
            }
            try
            {
                const bool ownerValid = owner && IsWindow(owner);
                if (ownerValid) EnableWindow(owner, FALSE);
                TranscriptEditorDlg dialog(request);
                INT_PTR r = dialog.DoModal(nullptr);
                if (ownerValid && IsWindow(owner)) EnableWindow(owner, TRUE);
                if (r == -1)
                {
                    exitCode = HRESULT_FROM_WIN32(GetLastError());
                    error = L"Could not open the embedded transcript editor.";
                }
                else if (r == IDOK)
                {
                    result.editedText = dialog.EditedText();
                    result.savedPath = dialog.SavedPath();
                    result.saved = dialog.SavedOnce();
                    result.replacedOriginal = dialog.ReplacedOriginal();
                    exitCode = result.saved ? S_OK : E_FAIL;
                    if (FAILED(exitCode)) error = L"The transcript editor closed without saving.";
                }
                else
                    exitCode = S_FALSE;
            }
            catch (...)
            {
                exitCode = E_UNEXPECTED;
                error = L"The embedded transcript editor failed unexpectedly.";
                if (owner && IsWindow(owner)) EnableWindow(owner, TRUE);
            }
            CoUninitialize();
        });

        bool sawQuit = false;
        int quitCode = 0;
        for (;;)
        {
            const DWORD wait = MsgWaitForMultipleObjects(1, &completed, FALSE, INFINITE, QS_ALLINPUT);
            if (wait == WAIT_OBJECT_0)
                break;
            if (wait == WAIT_OBJECT_0 + 1)
            {
                MSG message{};
                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
                {
                    if (message.message == WM_QUIT)
                    {
                        sawQuit = true;
                        quitCode = static_cast<int>(message.wParam);
                        continue;
                    }
                    TranslateMessage(&message);
                    DispatchMessageW(&message);
                }
                continue;
            }
            if (wait == WAIT_FAILED)
            {
                exitCode = HRESULT_FROM_WIN32(GetLastError());
                error = L"The main window message pump failed while the transcript editor was open.";
                break;
            }
        }
        worker.join();
        if (sawQuit) PostQuitMessage(quitCode);
    }
    catch (const std::exception&)
    {
        exitCode = E_FAIL;
        error = L"Could not start the embedded transcript editor thread.";
    }
    CloseHandle(completed);
    // The calling TranscribeDlg owns user-facing error reporting; avoid a
    // second modal box for the same editor failure.
    return exitCode;
}
