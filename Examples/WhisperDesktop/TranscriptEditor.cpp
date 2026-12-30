#include "stdafx.h"
#include "TranscriptEditor.h"
#include "Win11Chrome.h"
#include <WebView2.h>
#include <wrl.h>
#include <ShlObj.h>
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
        bool messageRegistered = false;
        bool navigationRegistered = false;
        std::wstring html;
        std::wstring loadMessage;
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

    std::wstring ReadGlossaryText()
    {
        const std::wstring path = GlossaryPath();
        if (path.empty()) return {};
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return {};
        std::string bytes;
        char buffer[4096];
        DWORD read = 0;
        while (ReadFile(file, buffer, sizeof(buffer), &read, nullptr) && read > 0)
        {
            bytes.append(buffer, read);
            if (bytes.size() > 1024 * 1024) break;
        }
        CloseHandle(file);
        if (bytes.size() >= 3 && (unsigned char)bytes[0] == 0xEF && (unsigned char)bytes[1] == 0xBB && (unsigned char)bytes[2] == 0xBF)
            bytes.erase(0, 3);
        return ToWide(bytes);
    }

    void WriteGlossaryText(const std::wstring& text)
    {
        const std::wstring path = GlossaryPath();
        if (path.empty()) return;
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return;
        const std::string bytes = ToUtf8(text);
        DWORD written = 0;
        if (!bytes.empty()) WriteFile(file, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
        CloseHandle(file);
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

    class TranscriptEditorDlg : public CDialogImpl<TranscriptEditorDlg>
    {
        const std::string& baseline;
        WhisperDesktop::Refinement::Format format;
        std::string output;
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
                            PostText(s, WM_TRANSCRIPT_ERROR, L"Microsoft Edge WebView2 Runtime could not be initialized. Install or update the Microsoft Edge WebView2 Runtime, then retry.");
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
                                                else if (msg.rfind(L"GLOSSARY_SAVE\n",0)==0) WriteGlossaryText(msg.substr(14));
                                                else if (msg==L"GLOSSARY_REQUEST")
                                                {
                                                    if (cur->webView) cur->webView->PostWebMessageAsString((L"GLOSSARY\n" + ReadGlossaryText()).c_str());
                                                }
                                                else if (msg==L"CANCEL") PostSimple(cur,WM_TRANSCRIPT_CANCEL);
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
                                                BOOL ok = FALSE;
                                                if (FAILED(args->get_IsSuccess(&ok)) || !ok)
                                                {
                                                    PostText(cur,WM_TRANSCRIPT_ERROR,L"The embedded transcript editor page failed to load.");
                                                    return S_OK;
                                                }
                                                if (cur->webView) cur->webView->PostWebMessageAsString(cur->loadMessage.c_str());
                                                return S_OK;
                                            }).Get(), &st->navigationToken);
                                    if (FAILED(hr))
                                    {
                                        PostText(st, WM_TRANSCRIPT_ERROR, L"Could not initialize the transcript editor page.");
                                        return S_OK;
                                    }
                                    st->navigationRegistered = true;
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
            }
            if (session->controller) session->controller->Close();
            session->webView.Reset(); session->controller.Reset(); session.reset();
        }

        void ResizeWebView()
        {
            if (!session || !session->controller) return;
            RECT r{}; ::GetClientRect(m_hWnd, &r); session->controller->put_Bounds(r);
        }

    public:
        static constexpr UINT IDD = IDD_TRANSCRIPT_EDITOR;
        TranscriptEditorDlg(const std::string& text, WhisperDesktop::Refinement::Format f)
            : baseline(text), format(f) {}
        ~TranscriptEditorDlg() { CloseWebView(); }
        const std::string& EditedText() const noexcept { return output; }

        BEGIN_MSG_MAP(TranscriptEditorDlg)
            MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
            MESSAGE_HANDLER(WM_SIZE, OnSize)
            MESSAGE_HANDLER(WM_TRANSCRIPT_SAVE, OnSave)
            MESSAGE_HANDLER(WM_TRANSCRIPT_SAVE_STRUCTURE, OnSaveStructure)
            MESSAGE_HANDLER(WM_TRANSCRIPT_CANCEL, OnCancelHost)
            MESSAGE_HANDLER(WM_TRANSCRIPT_ERROR, OnError)
            MESSAGE_HANDLER(WM_CLOSE, OnClose)
            COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
        END_MSG_MAP()

        LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL& handled)
        {
            WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
            handled = TRUE; SetWindowTextW(L"Review and edit transcript");
            CenterWindow();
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
            output = ToUtf8(*message);
            if (output.empty() || output.size() > 4 * 1024 * 1024)
            {
                MessageBoxW(L"The edited transcript is empty or exceeds the 4 MiB safety limit.", L"Transcript editor", MB_OK | MB_ICONWARNING);
                return 0;
            }
            const bool valid = regenerated
                ? WhisperDesktop::Refinement::validRegeneratedTiming(output, format)
                : WhisperDesktop::Refinement::sameSubtitleTiming(baseline, output, format);
            if (!valid)
            {
                output.clear();
                MessageBoxW(regenerated
                    ? L"The regenerated cue timings are invalid. Reset edits and try again."
                    : L"Cue numbering or timestamps differ from the loaded file. Reset edits and try again.",
                    L"Subtitle structure changed", MB_OK | MB_ICONWARNING);
                return 0;
            }
            EndDialog(IDOK); return 0;
        }
        LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&) { EndDialog(IDCANCEL); return 0; }
        LRESULT OnCancelHost(UINT, WPARAM, LPARAM, BOOL&) { EndDialog(IDCANCEL); return 0; }
        LRESULT OnError(UINT, WPARAM, LPARAM payload, BOOL&)
        {
            std::unique_ptr<std::wstring> message(reinterpret_cast<std::wstring*>(payload));
            if (message) MessageBoxW(message->c_str(), L"Transcript editor", MB_OK | MB_ICONERROR);
            EndDialog(IDCANCEL); return 0;
        }
        LRESULT OnCancel(UINT, INT, HWND, BOOL&) { EndDialog(IDCANCEL); return 0; }
    };
}

HRESULT showTranscriptEditor(HWND owner, const std::string& initialText,
    WhisperDesktop::Refinement::Format format, std::string& editedText)
{
    editedText.clear();
    HRESULT result = S_FALSE;
    std::wstring error;
    try
    {
        // WebView2 owns its own STA message pump; the Whisper UI stays on its
        // existing MTA apartment used by Media Foundation.
        std::thread worker([&]()
        {
            HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (FAILED(co))
            {
                result = co; error = L"Could not initialize the editor's single-threaded COM apartment."; return;
            }
            {
                // The caller's HWND belongs to the main MTA thread. Avoid a
                // cross-thread modal owner while that thread is waiting on join.
                TranscriptEditorDlg dialog(initialText, format);
                INT_PTR r = dialog.DoModal(nullptr);
                if (r == -1) { result = HRESULT_FROM_WIN32(GetLastError()); error = L"Could not open the embedded transcript editor."; }
                else if (r == IDOK) { editedText = dialog.EditedText(); result = editedText.empty() ? E_FAIL : S_OK; }
                else result = S_FALSE;
            }
            CoUninitialize();
        });
        worker.join();
    }
    catch (const std::exception&)
    {
        result = E_FAIL; error = L"Could not start the embedded transcript editor thread.";
    }
    if (FAILED(result) && owner && IsWindow(owner))
        MessageBoxW(owner, error.c_str(), L"Transcript editor", MB_OK | MB_ICONERROR);
    return result;
}
