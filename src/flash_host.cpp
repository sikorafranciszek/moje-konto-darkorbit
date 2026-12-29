#include "flash_host.h"
#include <cstdio>
#include <stdexcept>

static const CLSID FLASH = {0xD27CDB6E, 0xAE6D, 0x11cf, {0x96, 0xB8, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};

static const IID IFLASH = {0xD27CDB6C, 0xAE6D, 0x11cf, {0x96, 0xB8, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};

static const IID EVENTS = {0xD27CDB6D, 0xAE6D, 0x11cf, {0x96, 0xB8, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};

static void check(HRESULT hr, const char* what) {
    if (SUCCEEDED(hr)) return;
    char text[160];
    sprintf_s(text, "%s (0x%08lX)", what, (unsigned long) hr);
    throw std::runtime_error(text);
}

FlashHost::FlashHost(HWND window, const std::wstring& ocxPath) : window(window) {
    HMODULE lib = LoadLibraryW(ocxPath.c_str());
    if (!lib) check(HRESULT_FROM_WIN32(GetLastError()), "Nie udało się wczytać pliku Flash");
    auto getClass = (HRESULT(STDAPICALLTYPE*)(REFCLSID, REFIID, void**)) GetProcAddress(lib, "DllGetClassObject");
    if (!getClass) throw std::runtime_error("To nie jest kontrolka Flash");

    IClassFactory* factory = nullptr;
    check(getClass(FLASH, IID_PPV_ARGS(&factory)), "Flash nie udostępnił kontrolki");
    HRESULT hr = factory->CreateInstance(nullptr, IID_PPV_ARGS(&object));
    factory->Release();
    check(hr, "Nie udało się utworzyć Flasha");

    check(object->SetClientSite(this), "Flash odrzucił okno");
    IPersistStreamInit* persist = nullptr;
    if (SUCCEEDED(object->QueryInterface(&persist))) {
        persist->InitNew();
        persist->Release();
    }
    check(object->QueryInterface(IFLASH, (void**) &flash), "Flash nie ma interfejsu sterowania");
    ITypeLib* types = nullptr;
    ITypeInfo* dispatch = nullptr;
    HREFTYPE direct;
    check(LoadTypeLibEx(ocxPath.c_str(), REGKIND_NONE, &types), "Plik Flash nie ma opisu ustawień");
    check(types->GetTypeInfoOfGuid(IFLASH, &dispatch), "Plik Flash nie ma opisu ustawień");
    check(dispatch->GetRefTypeOfImplType((UINT) -1, &direct), "Nieznana wersja Flasha");
    check(dispatch->GetRefTypeInfo(direct, &info), "Nieznana wersja Flasha");
    dispatch->Release();
    types->Release();

    IConnectionPointContainer* points = nullptr;
    check(object->QueryInterface(&points), "Flash nie zgłasza zdarzeń");
    hr = points->FindConnectionPoint(EVENTS, &events);
    points->Release();
    check(hr, "Flash nie zgłasza zdarzeń");
    check(events->Advise(static_cast<IDispatch*>(this), &eventsCookie), "Flash nie zgłasza zdarzeń");

    set(L"WMode", L"direct"); // Needed for 3D, and only read before the control is shown
    set(L"AllowScriptAccess", L"always");
    set(L"Quality2", L"high");
    set(L"Scale", L"noscale");
    set(L"SAlign", L"tl");

    RECT rect;
    GetClientRect(window, &rect);
    check(object->DoVerb(OLEIVERB_INPLACEACTIVATE, nullptr, this, 0, window, &rect), "Nie udało się pokazać Flasha");
    check(object->QueryInterface(&inPlace), "Flash nie działa w oknie");
    resize();
}

void FlashHost::load(const std::wstring& movie, const std::wstring& base, const std::wstring& flashVars) {
    set(L"Base", base);
    set(L"FlashVars", flashVars);
    set(L"Movie", movie);
}

void FlashHost::resize() {
    if (!inPlace) return;
    RECT rect;
    GetClientRect(window, &rect);
    inPlace->SetObjectRects(&rect, &rect);
}

void FlashHost::close() {
    if (events) { events->Unadvise(eventsCookie); events->Release(); events = nullptr; }
    if (active) { active->Release(); active = nullptr; }
    if (inPlace) { inPlace->InPlaceDeactivate(); inPlace->Release(); inPlace = nullptr; }
    if (info) { info->Release(); info = nullptr; }
    if (flash) { flash->Release(); flash = nullptr; }
    if (object) { object->Close(OLECLOSE_NOSAVE); object->SetClientSite(nullptr); object->Release(); object = nullptr; }
}

bool FlashHost::translate(MSG& msg) {
    return active && msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST && active->TranslateAccelerator(&msg) == S_OK;
}

DISPID FlashHost::id(const wchar_t* property) {
    DISPID result;
    auto name = const_cast<LPOLESTR>(property);
    check(info->GetIDsOfNames(&name, 1, &result), "Brak ustawienia we Flashu");
    return result;
}

void FlashHost::set(const wchar_t* property, const std::wstring& value) {
    invoke(property, DISPATCH_PROPERTYPUT, value);
}

void FlashHost::invoke(const wchar_t* member, WORD kind, const std::wstring& value) {
    VARIANT arg;
    arg.vt = VT_BSTR;
    arg.bstrVal = SysAllocStringLen(value.data(), (UINT) value.size());
    DISPID put = DISPID_PROPERTYPUT;
    bool isPut = kind == DISPATCH_PROPERTYPUT;
    DISPPARAMS params = {&arg, isPut ? &put : nullptr, 1, isPut ? 1u : 0u};
    HRESULT hr = info->Invoke(flash, id(member), kind, &params, nullptr, nullptr, nullptr);
    VariantClear(&arg);
    check(hr, "Flash odrzucił ustawienie");
}

long FlashHost::number(const wchar_t* property) {
    VARIANT result;
    VariantInit(&result);
    DISPPARAMS none = {};
    HRESULT hr = info->Invoke(flash, id(property), DISPATCH_PROPERTYGET, &none, &result, nullptr, nullptr);
    return SUCCEEDED(hr) && SUCCEEDED(VariantChangeType(&result, &result, 0, VT_I4)) ? result.lVal : -1;
}

STDMETHODIMP FlashHost::Invoke(DISPID event, REFIID, LCID, WORD, DISPPARAMS* params, VARIANT*, EXCEPINFO*, UINT*) {
    auto arg = [&](UINT i) { // Arguments come last to first
        const VARIANT& v = params->rgvarg[params->cArgs - 1 - i];
        BSTR s = v.vt == VT_BSTR ? v.bstrVal : v.vt == (VT_BSTR | VT_BYREF) ? *v.pbstrVal : nullptr;
        return std::wstring(s ? s : L"", s ? SysStringLen(s) : 0);
    };
    try {
        if (event == 0xC5 && params->cArgs == 1) { // FlashCall
            invoke(L"SetReturnValue", DISPATCH_METHOD, onCall(arg(0)));
            return S_OK;
        }
        if (event == 0x96 && params->cArgs == 2) { // FSCommand
            onCommand(arg(0), arg(1));
            return S_OK;
        }
    } catch (const std::exception&) { return E_FAIL; }
    return DISP_E_MEMBERNOTFOUND;
}

STDMETHODIMP FlashHost::QueryInterface(REFIID id, void** out) {
    if (id == IID_IUnknown || id == IID_IOleClientSite) *out = static_cast<IOleClientSite*>(this);
    else if (id == IID_IOleWindow || id == IID_IOleInPlaceSite) *out = static_cast<IOleInPlaceSite*>(this);
    else if (id == IID_IOleInPlaceUIWindow || id == IID_IOleInPlaceFrame) *out = static_cast<IOleInPlaceFrame*>(this);
    else if (id == IID_IDispatch || id == EVENTS) *out = static_cast<IDispatch*>(this);
    else { *out = nullptr; return E_NOINTERFACE; }
    return S_OK;
}

STDMETHODIMP FlashHost::GetWindowContext(IOleInPlaceFrame** frame, IOleInPlaceUIWindow** doc, LPRECT pos, LPRECT clip,
                                         LPOLEINPLACEFRAMEINFO info) {
    *frame = this;
    *doc = nullptr;
    GetClientRect(window, pos);
    *clip = *pos;
    info->fMDIApp = FALSE;
    info->hwndFrame = window;
    info->haccel = nullptr;
    info->cAccelEntries = 0;
    return S_OK;
}

STDMETHODIMP FlashHost::SetActiveObject(IOleInPlaceActiveObject* object, LPCOLESTR) {
    if (object) object->AddRef();
    if (active) active->Release();
    active = object;
    return S_OK;
}
