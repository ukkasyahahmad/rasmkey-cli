#include "service.h"
#include "keys.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <wrl/implements.h>

using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Make;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

namespace {

std::wstring WideText(const char *text) {
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
    if (!size) return {};
    std::wstring result(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, result.data(), size);
    result.pop_back();
    return result;
}

class EditSession final : public RuntimeClass<RuntimeClassFlags<ClassicCom>, ITfEditSession> {
public:
    explicit EditSession(std::function<HRESULT(TfEditCookie)> edit) : edit_(std::move(edit)) {}

    STDMETHODIMP DoEditSession(TfEditCookie cookie) override {
        try {
            return edit_(cookie);
        } catch (const std::bad_alloc &) {
            return E_OUTOFMEMORY;
        }
    }

private:
    std::function<HRESULT(TfEditCookie)> edit_;
};

// The first Windows adapter uses a passive, numbered panel. It never takes focus
// away from the document. Number keys accept candidates and Esc keeps the draft.
class CandidatePanel {
public:
    ~CandidatePanel() { Hide(); }

    void Hide() {
        if (window_) DestroyWindow(std::exchange(window_, nullptr));
        count_ = 0;
    }
    size_t Count() const { return count_; }

    void Show(ITfContext *context, ITfRange *range, TfEditCookie cookie, const char *text) {
        Hide();
        std::wstring options = WideText(text);
        std::wstring label;
        size_t start = 0;
        while (start < options.size() && count_ < 9) {
            const auto end = options.find(L'\n', start);
            ++count_;
            label += L"  " + std::to_wstring(count_) + L"   ";
            label += options.substr(start, end == std::wstring::npos ? end : end - start);
            label += L"  \r\n";
            if (end == std::wstring::npos) break;
            start = end + 1;
        }

        ComPtr<ITfContextView> view;
        RECT caret{};
        HWND owner = nullptr;
        BOOL clipped = FALSE;
        if (FAILED(context->GetActiveView(&view)) || FAILED(view->GetWnd(&owner)) ||
            !owner || !range) {
            count_ = 0;
            return;
        }
        if (FAILED(view->GetTextExt(cookie, range, &caret, &clipped)) &&
            !GetWindowRect(owner, &caret)) {
            count_ = 0;
            return;
        }
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
            L"STATIC", label.c_str(), WS_POPUP | WS_BORDER | SS_LEFT | SS_NOPREFIX,
            caret.left, caret.bottom, 240, static_cast<int>(28 * count_ + 4),
            owner, nullptr, module, nullptr);
        if (!window_) {
            count_ = 0;
            return;
        }
        SendMessageW(window_, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), FALSE);
        ShowWindow(window_, SW_SHOWNOACTIVATE);
    }

private:
    HWND window_ = nullptr;
    size_t count_ = 0;
};

bool KeyboardDisabled(ITfContext *context) {
    ComPtr<ITfCompartmentMgr> manager;
    if (FAILED(context->QueryInterface(IID_PPV_ARGS(&manager)))) return false;
    for (const GUID *id : {&GUID_COMPARTMENT_KEYBOARD_DISABLED, &GUID_COMPARTMENT_EMPTYCONTEXT}) {
        ComPtr<ITfCompartment> compartment;
        VARIANT value;
        VariantInit(&value);
        const bool disabled = SUCCEEDED(manager->GetCompartment(*id, &compartment)) &&
            SUCCEEDED(compartment->GetValue(&value)) && value.vt == VT_I4 && value.lVal != 0;
        VariantClear(&value);
        if (disabled) return true;
    }
    return false;
}

class TextService final : public RuntimeClass<RuntimeClassFlags<ClassicCom>,
        ITfTextInputProcessor, ITfKeyEventSink, ITfCompositionSink, ITfThreadMgrEventSink> {
public:
    TextService() { RetainModule(); }
    ~TextService() {
        rasmkey_session_free(engine_);
        ReleaseModule();
    }

    STDMETHODIMP Activate(ITfThreadMgr *manager, TfClientId client) override {
        client_ = client;
        manager_ = manager;
        ComPtr<ITfKeystrokeMgr> keys;
        HRESULT hr = manager_.As(&keys);
        if (SUCCEEDED(hr)) hr = keys->AdviseKeyEventSink(client_, this, TRUE);
        if (SUCCEEDED(hr)) {
            ComPtr<ITfSource> source;
            hr = manager_.As(&source);
            if (SUCCEEDED(hr)) {
                hr = source->AdviseSink(__uuidof(ITfThreadMgrEventSink),
                    static_cast<ITfThreadMgrEventSink *>(this), &focus_cookie_);
            }
        }
        if (FAILED(hr)) Deactivate();
        return hr;
    }

    STDMETHODIMP Deactivate() override {
        FinishDocument();
        if (manager_) {
            ComPtr<ITfSource> source;
            if (focus_cookie_ != TF_INVALID_COOKIE && SUCCEEDED(manager_.As(&source))) {
                source->UnadviseSink(focus_cookie_);
            }
            ComPtr<ITfKeystrokeMgr> keys;
            if (SUCCEEDED(manager_.As(&keys))) keys->UnadviseKeyEventSink(client_);
            manager_.Reset();
        }
        focus_cookie_ = TF_INVALID_COOKIE;
        client_ = TF_CLIENTID_NULL;
        return S_OK;
    }

    STDMETHODIMP OnSetFocus(BOOL foreground) override {
        if (!foreground) FinishDocument();
        return S_OK;
    }

    STDMETHODIMP OnSetFocus(ITfDocumentMgr *, ITfDocumentMgr *) override {
        FinishDocument();
        return S_OK;
    }

    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr *) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr *) override { return S_OK; }
    STDMETHODIMP OnPushContext(ITfContext *) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext *) override { return S_OK; }

    STDMETHODIMP OnTestKeyDown(ITfContext *context, WPARAM key, LPARAM flags, BOOL *eaten) override {
        *eaten = FALSE;
        if (!context || KeyboardDisabled(context)) return S_OK;
        const KeyEvent event = ReadKey(key, flags, panel_.Count());
        // Ask to see the key when there is pending text. OnKeyDown can commit
        // that text and still pass the original key to the host.
        *eaten = composition_ || (event.undo && correction_) || event.kind == RASMKEY_KEY;
        return S_OK;
    }

    STDMETHODIMP OnKeyDown(ITfContext *context, WPARAM key, LPARAM flags, BOOL *eaten) override {
        *eaten = FALSE;
        if (!context || KeyboardDisabled(context)) return S_OK;
        if (context_.Get() && context_.Get() != context) FinishDocument();

        const KeyEvent event = ReadKey(key, flags, panel_.Count());
        const HRESULT hr = Edit(context, [&](TfEditCookie cookie) {
            if (event.undo && Undo(context, cookie)) {
                *eaten = TRUE;
                return S_OK;
            }
            correction_.reset();
            return Apply(context, cookie, event, eaten);
        });
        if (FAILED(hr)) {
            *eaten = FALSE;
            if (composition_) FinishDocument();
        }
        return S_OK;
    }

    STDMETHODIMP OnTestKeyUp(ITfContext *, WPARAM, LPARAM, BOOL *eaten) override {
        *eaten = FALSE;
        return S_OK;
    }
    STDMETHODIMP OnKeyUp(ITfContext *, WPARAM, LPARAM, BOOL *eaten) override {
        *eaten = FALSE;
        return S_OK;
    }
    STDMETHODIMP OnPreservedKey(ITfContext *, REFGUID, BOOL *eaten) override {
        *eaten = FALSE;
        return S_OK;
    }

    STDMETHODIMP OnCompositionTerminated(TfEditCookie, ITfComposition *composition) override {
        if (composition_.Get() == composition) ResetDocument();
        return S_OK;
    }

private:
    struct Correction {
        ComPtr<ITfRange> range;
        std::wstring text;
        std::wstring original;
    };

    HRESULT Edit(ITfContext *context, std::function<HRESULT(TfEditCookie)> operation) {
        auto session = Make<EditSession>(std::move(operation));
        if (!session) return E_OUTOFMEMORY;
        HRESULT result = E_FAIL;
        const HRESULT hr = context->RequestEditSession(client_, session.Get(),
            TF_ES_SYNC | TF_ES_READWRITE, &result);
        return FAILED(hr) ? hr : result;
    }

    void ResetDocument() {
        panel_.Hide();
        composition_.Reset();
        context_.Reset();
        correction_.reset();
        rasmkey_session_free(engine_);
        engine_ = rasmkey_session_new();
    }

    void FinishDocument() {
        if (context_ && composition_) {
            ComPtr<ITfContext> context = context_;
            Edit(context.Get(), [&](TfEditCookie cookie) {
                BOOL ignored = FALSE;
                return Apply(context.Get(), cookie, {}, &ignored);
            });
        }
        ResetDocument();
    }

    HRESULT BeginComposition(ITfContext *context, TfEditCookie cookie) {
        ComPtr<ITfInsertAtSelection> insert;
        HRESULT hr = context->QueryInterface(IID_PPV_ARGS(&insert));
        if (FAILED(hr)) return hr;
        ComPtr<ITfRange> range;
        hr = insert->InsertTextAtSelection(cookie, TF_IAS_QUERYONLY, nullptr, 0, &range);
        if (FAILED(hr)) return hr;
        ComPtr<ITfContextComposition> owner;
        hr = context->QueryInterface(IID_PPV_ARGS(&owner));
        if (FAILED(hr)) return hr;
        hr = owner->StartComposition(cookie, range.Get(), this, &composition_);
        if (SUCCEEDED(hr)) context_ = context;
        return hr;
    }

    static HRESULT SetCaret(ITfContext *context, ITfRange *range, TfEditCookie cookie) {
        ComPtr<ITfRange> caret;
        HRESULT hr = range->Clone(&caret);
        if (FAILED(hr)) return hr;
        hr = caret->Collapse(cookie, TF_ANCHOR_END);
        if (FAILED(hr)) return hr;
        TF_SELECTION selection{caret.Get(), {TF_AE_NONE, FALSE}};
        return context->SetSelection(cookie, 1, &selection);
    }

    HRESULT Write(ITfContext *context, TfEditCookie cookie, const std::wstring &text,
                  bool commit, ComPtr<ITfRange> &range) {
        if (!composition_ && !commit) {
            const HRESULT hr = BeginComposition(context, cookie);
            if (FAILED(hr)) return hr;
        }

        HRESULT hr;
        if (composition_) {
            hr = composition_->GetRange(&range);
            if (FAILED(hr)) return hr;
            hr = range->SetText(cookie, 0, text.data(), static_cast<LONG>(text.size()));
            if (FAILED(hr)) return hr;
            if (commit || text.empty()) {
                auto finished = std::move(composition_);
                hr = finished->EndComposition(cookie);
            }
        } else {
            ComPtr<ITfInsertAtSelection> insert;
            hr = context->QueryInterface(IID_PPV_ARGS(&insert));
            if (FAILED(hr)) return hr;
            hr = insert->InsertTextAtSelection(cookie, 0, text.data(),
                static_cast<LONG>(text.size()), &range);
        }
        return FAILED(hr) ? hr : SetCaret(context, range.Get(), cookie);
    }

    HRESULT Apply(ITfContext *context, TfEditCookie cookie, KeyEvent event, BOOL *eaten) {
        const auto release = &rasmkey_reply_free;
        std::unique_ptr<RasmKeyReply, decltype(release)> reply(
            rasmkey_handle(engine_, event.kind, event.value, event.layer), release);
        if (!reply) return E_FAIL;
        const RasmKeyEdit edit = rasmkey_reply_view(reply.get());
        ComPtr<ITfRange> range;
        if (edit.commit) {
            const auto text = WideText(edit.commit);
            const HRESULT hr = Write(context, cookie, text, true, range);
            if (FAILED(hr)) return hr;
            if (edit.original) {
                correction_ = std::make_unique<Correction>(
                    Correction{range, text, WideText(edit.original)});
                context_ = context;
            }
        }
        if (edit.preedit) {
            range.Reset();
            const HRESULT hr = Write(context, cookie, WideText(edit.preedit), false, range);
            if (FAILED(hr)) return hr;
        }
        if (edit.candidates && composition_) {
            range.Reset();
            if (SUCCEEDED(composition_->GetRange(&range))) {
                panel_.Show(context, range.Get(), cookie, edit.candidates);
            }
            if (!panel_.Count()) {
                // A host that supplies no caret geometry still receives the
                // writer's literal word and original space.
                return Apply(context, cookie, {RASMKEY_CANCEL}, eaten);
            }
        } else {
            panel_.Hide();
        }
        *eaten = edit.handled;
        return S_OK;
    }

    bool Undo(ITfContext *context, TfEditCookie cookie) {
        if (!correction_ || context_.Get() != context) return false;
        TF_SELECTION selection{};
        ULONG fetched = 0;
        if (FAILED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &fetched)) ||
            fetched != 1) {
            return false;
        }
        ComPtr<ITfRange> caret;
        caret.Attach(selection.range);
        LONG comparison = 0;
        BOOL empty = FALSE;
        if (FAILED(caret->IsEmpty(cookie, &empty)) || !empty ||
            FAILED(correction_->range->CompareEnd(cookie, caret.Get(), TF_ANCHOR_END, &comparison)) ||
            comparison != 0) {
            return false;
        }

        std::wstring current(correction_->text.size() + 1, L'\0');
        ULONG read = 0;
        if (FAILED(correction_->range->GetText(cookie, 0, current.data(),
                       static_cast<ULONG>(current.size()), &read))) return false;
        current.resize(read);
        if (current != correction_->text) return false;

        auto &range = correction_->range;
        const auto &original = correction_->original;
        if (FAILED(range->SetText(cookie, 0, original.data(), static_cast<LONG>(original.size())))) {
            return false;
        }
        SetCaret(context, range.Get(), cookie);
        correction_.reset();
        return true;
    }

    TfClientId client_ = TF_CLIENTID_NULL;
    DWORD focus_cookie_ = TF_INVALID_COOKIE;
    ComPtr<ITfThreadMgr> manager_;
    ComPtr<ITfContext> context_;
    ComPtr<ITfComposition> composition_;
    std::unique_ptr<Correction> correction_;
    CandidatePanel panel_;
    RasmKeySession *engine_ = rasmkey_session_new();
};

} // namespace

HRESULT CreateTextService(REFIID iid, void **object) {
    auto service = Make<TextService>();
    return service ? service.CopyTo(iid, object) : E_OUTOFMEMORY;
}
