// DK Secret Link 愛 - UI minima: logo pequena no preto + barrinha de link embaixo.
// Cola o link do YouTube, Enter baixa (motor externo), arrasta a logo pra playlist.
//
// v1.0.2: logo bem menor (tamanho de logo mesmo, pedido do DK) e
// download mais rapido no motor. Arrastar continua valendo na area preta
// inteira acima da barra, nao so em cima da logo pequena.
// v1.0.1: a barrinha e um EDIT nativo do Windows por cima do desenho.
// No FL Studio as teclas nao chegavam no plugin (o host fica com o foco e
// trata tudo como atalho), entao digitar/colar nao funcionava. Um controle
// filho de verdade recebe foco de teclado dentro do FL: digita, Ctrl+V cola,
// Enter baixa, botao direito cola o link da area de transferencia.
// macOS: mesma ideia com NSTextField nativo (DKSecretLinkMac.mm):
// clica na barra, Cmd+V cola, Enter baixa, botao direito cola.
#ifndef NOMINMAX
# define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
# define WIN32_LEAN_AND_MEAN
#endif

#include "DistrhoUI.hpp"
#include "LogoAi.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
# include <windows.h>
# include <shellapi.h>
# include <shlobj.h> // DROPFILES
# include <objidl.h>
# include <ole2.h>
#elif defined(__APPLE__)
# include "DKSecretLinkMac.hpp"
# include <sys/stat.h>
#endif

namespace {

// ---------------------------------------------------------------- utilidades

std::string trim(const std::string& s)
{
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string toLower(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string baseName(const std::string& path)
{
    const std::size_t p = path.find_last_of("\\/");
    return p == std::string::npos ? path : path.substr(p + 1);
}

std::string dirName(const std::string& path)
{
    const std::size_t p = path.find_last_of("\\/");
    return p == std::string::npos ? std::string() : path.substr(0, p);
}

bool looksLikeYouTube(const std::string& url)
{
    const std::string u = toLower(trim(url));
    if (u.empty() || u.find(' ') != std::string::npos) return false;
    return u.find("youtube.com") != std::string::npos
        || u.find("youtu.be") != std::string::npos
        || u.find("youtube-nocookie.com") != std::string::npos;
}

#ifdef _WIN32
const char kSep = '\\';
#else
const char kSep = '/';
#endif

std::string joinPath(const std::string& a, const std::string& b)
{
    if (a.empty()) return b;
    if (a.back() == '\\' || a.back() == '/') return a + b;
    return a + kSep + b;
}

// ---------------------------------------------------------------- Windows

#ifdef _WIN32

std::wstring utf8ToWide(const std::string& s)
{
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring w(static_cast<std::size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

std::string wideToUtf8(const std::wstring& w)
{
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return std::string();
    std::string s(static_cast<std::size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}

std::string envUtf8(const char* name)
{
    const DWORD n = GetEnvironmentVariableW(utf8ToWide(name).c_str(), nullptr, 0);
    if (n == 0) return std::string();
    std::wstring w(n, L'\0');
    const DWORD got = GetEnvironmentVariableW(utf8ToWide(name).c_str(), &w[0], n);
    if (got == 0 || got >= n) return std::string();
    w.resize(got);
    return wideToUtf8(w);
}

bool fileExists(const std::string& path)
{
    const DWORD attr = GetFileAttributesW(utf8ToWide(path).c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

void ensureDir(const std::string& path)
{
    if (path.empty()) return;
    // cria a cadeia inteira, ignorando o que ja existe
    std::string cur;
    std::size_t i = 0;
    if (path.size() >= 2 && path[1] == ':') { cur = path.substr(0, 2); i = 2; }
    while (i < path.size()) {
        std::size_t j = path.find_first_of("\\/", i);
        if (j == std::string::npos) j = path.size();
        if (j > i) {
            if (!cur.empty() && cur.back() != '\\') cur += '\\';
            cur += path.substr(i, j - i);
            CreateDirectoryW(utf8ToWide(cur).c_str(), nullptr);
        }
        i = j + 1;
    }
}

std::string moduleDir()
{
    HMODULE mod = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                                | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&moduleDir), &mod) || mod == nullptr)
        return std::string();
    wchar_t buf[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(mod, buf, DWORD(sizeof(buf) / sizeof(buf[0])));
    if (n == 0) return std::string();
    return dirName(wideToUtf8(std::wstring(buf, n)));
}

std::string quoteArg(const std::string& arg)
{
    std::string out = "\"";
    for (char c : arg) {
        if (c == '"') out += '\\';
        out += c;
    }
    if (!arg.empty() && arg.back() == '\\') out += '\\'; // nao escapar a aspa final
    out += '"';
    return out;
}

bool spawnDetached(const std::string& exe, const std::vector<std::string>& args)
{
    std::string cmd = quoteArg(exe);
    for (const std::string& a : args) { cmd += ' '; cmd += quoteArg(a); }
    std::wstring wcmd = utf8ToWide(cmd);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(utf8ToWide(exe).c_str(), &wcmd[0], nullptr, nullptr, FALSE,
                                   CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!ok) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

std::string clipboardText(HWND hwnd)
{
    std::string out;
    if (!OpenClipboard(hwnd)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(h))) {
            out = wideToUtf8(p);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

void removeFile(const std::string& path)
{
    DeleteFileW(utf8ToWide(path).c_str());
}

bool readTextFile(const std::string& path, std::string& out)
{
    HANDLE h = CreateFileW(utf8ToWide(path).c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    out.clear();
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0)
        out.append(buf, got);
    CloseHandle(h);
    return true;
}

void openExplorerSelect(const std::string& file)
{
    const std::wstring params = L"/select,\"" + utf8ToWide(file) + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", params.c_str(), nullptr, SW_SHOWNORMAL);
}

// --- OLE drag-and-drop de arquivo (CF_HDROP), pra soltar na playlist do FL ---

class FileDropSource : public IDropSource
{
public:
    FileDropSource() : fRef(1) {}
    virtual ~FileDropSource() = default;
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IDropSource) {
            *ppv = static_cast<IDropSource*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ULONG(InterlockedIncrement(&fRef)); }
    STDMETHODIMP_(ULONG) Release() override
    {
        const LONG r = InterlockedDecrement(&fRef);
        if (r == 0) delete this;
        return ULONG(r);
    }
    STDMETHODIMP QueryContinueDrag(BOOL escPressed, DWORD keyState) override
    {
        if (escPressed) return DRAGDROP_S_CANCEL;
        if (!(keyState & MK_LBUTTON)) return DRAGDROP_S_DROP;
        return S_OK;
    }
    STDMETHODIMP GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
private:
    LONG fRef;
};

class FileEnumFormatEtc : public IEnumFORMATETC
{
public:
    explicit FileEnumFormatEtc(const FORMATETC& fmt) : fRef(1), fFmt(fmt), fIndex(0) {}
    virtual ~FileEnumFormatEtc() = default;
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IEnumFORMATETC) {
            *ppv = static_cast<IEnumFORMATETC*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ULONG(InterlockedIncrement(&fRef)); }
    STDMETHODIMP_(ULONG) Release() override
    {
        const LONG r = InterlockedDecrement(&fRef);
        if (r == 0) delete this;
        return ULONG(r);
    }
    STDMETHODIMP Next(ULONG count, FORMATETC* out, ULONG* fetched) override
    {
        ULONG done = 0;
        while (done < count && fIndex < 1) { out[done++] = fFmt; ++fIndex; }
        if (fetched) *fetched = done;
        return done == count ? S_OK : S_FALSE;
    }
    STDMETHODIMP Skip(ULONG count) override
    {
        fIndex += count;
        return fIndex <= 1 ? S_OK : S_FALSE;
    }
    STDMETHODIMP Reset() override { fIndex = 0; return S_OK; }
    STDMETHODIMP Clone(IEnumFORMATETC** ppv) override
    {
        auto* clone = new FileEnumFormatEtc(fFmt);
        clone->fIndex = fIndex;
        *ppv = clone;
        return S_OK;
    }
private:
    LONG fRef;
    FORMATETC fFmt;
    ULONG fIndex;
};

class FileDataObject : public IDataObject
{
public:
    explicit FileDataObject(const std::wstring& file) : fRef(1), fFile(file) {}
    virtual ~FileDataObject() = default;
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IDataObject) {
            *ppv = static_cast<IDataObject*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ULONG(InterlockedIncrement(&fRef)); }
    STDMETHODIMP_(ULONG) Release() override
    {
        const LONG r = InterlockedDecrement(&fRef);
        if (r == 0) delete this;
        return ULONG(r);
    }
    STDMETHODIMP GetData(FORMATETC* fmt, STGMEDIUM* medium) override
    {
        if (fmt == nullptr || medium == nullptr) return E_INVALIDARG;
        if (fmt->cfFormat != CF_HDROP || !(fmt->tymed & TYMED_HGLOBAL))
            return DV_E_FORMATETC;
        const std::size_t bytes = sizeof(DROPFILES) + (fFile.size() + 2) * sizeof(wchar_t);
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
        if (h == nullptr) return E_OUTOFMEMORY;
        auto* drop = static_cast<DROPFILES*>(GlobalLock(h));
        if (drop == nullptr) { GlobalFree(h); return E_OUTOFMEMORY; }
        drop->pFiles = sizeof(DROPFILES);
        drop->fWide = TRUE;
        wchar_t* list = reinterpret_cast<wchar_t*>(reinterpret_cast<char*>(drop) + sizeof(DROPFILES));
        std::memcpy(list, fFile.c_str(), fFile.size() * sizeof(wchar_t));
        // terminadores: fim do caminho + fim da lista ja zerados pelo GMEM_ZEROINIT
        GlobalUnlock(h);
        medium->tymed = TYMED_HGLOBAL;
        medium->hGlobal = h;
        medium->pUnkForRelease = nullptr;
        return S_OK;
    }
    STDMETHODIMP GetDataHere(FORMATETC*, STGMEDIUM*) override { return E_NOTIMPL; }
    STDMETHODIMP QueryGetData(FORMATETC* fmt) override
    {
        if (fmt == nullptr) return E_INVALIDARG;
        if (fmt->cfFormat != CF_HDROP) return DV_E_FORMATETC;
        if (!(fmt->tymed & TYMED_HGLOBAL)) return DV_E_TYMED;
        return S_OK;
    }
    STDMETHODIMP GetCanonicalFormatEtc(FORMATETC*, FORMATETC* out) override
    {
        if (out) out->ptd = nullptr;
        return DATA_S_SAMEFORMATETC;
    }
    STDMETHODIMP SetData(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    STDMETHODIMP EnumFormatEtc(DWORD direction, IEnumFORMATETC** ppv) override
    {
        if (direction != DATADIR_GET) return E_NOTIMPL;
        FORMATETC fmt{};
        fmt.cfFormat = CF_HDROP;
        fmt.ptd = nullptr;
        fmt.dwAspect = DVASPECT_CONTENT;
        fmt.lindex = -1;
        fmt.tymed = TYMED_HGLOBAL;
        *ppv = new FileEnumFormatEtc(fmt);
        return S_OK;
    }
    STDMETHODIMP DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override
    { return OLE_E_ADVISENOTSUPPORTED; }
    STDMETHODIMP DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    STDMETHODIMP EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }
private:
    LONG fRef;
    std::wstring fFile;
};

bool oleDragFile(const std::string& file)
{
    const HRESULT hrInit = OleInitialize(nullptr);
    const bool needUninit = SUCCEEDED(hrInit);
    // RPC_E_CHANGED_MODE: thread ja inicializada de outro jeito, tenta mesmo assim
    ReleaseCapture();
    auto* data = new FileDataObject(utf8ToWide(file));
    auto* source = new FileDropSource();
    DWORD effect = DROPEFFECT_NONE;
    const HRESULT hr = DoDragDrop(data, source, DROPEFFECT_COPY, &effect);
    data->Release();
    source->Release();
    if (needUninit) OleUninitialize();
    return hr == DRAGDROP_S_DROP && effect != DROPEFFECT_NONE;
}

#elif defined(__APPLE__) // macOS: POSIX aqui, Cocoa em DKSecretLinkMac.mm

std::string envUtf8(const char* name)
{
    const char* v = std::getenv(name);
    return v != nullptr ? v : "";
}
bool fileExists(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
void ensureDir(const std::string& path)
{
    if (path.empty()) return;
    // cria a cadeia inteira (mkdir -p), ignorando o que ja existe
    std::string cur;
    std::size_t i = 0;
    if (path[0] == '/') { cur = "/"; i = 1; }
    while (i < path.size()) {
        std::size_t j = path.find('/', i);
        if (j == std::string::npos) j = path.size();
        if (j > i) {
            if (!cur.empty() && cur.back() != '/') cur += '/';
            cur += path.substr(i, j - i);
            ::mkdir(cur.c_str(), 0755);
        }
        i = j + 1;
    }
}
std::string moduleDir() { return DKMac::moduleDir(); }
bool spawnDetached(const std::string& exe, const std::vector<std::string>& args)
{
    return DKMac::spawnDetached(exe, args);
}
std::string clipboardText(void*) { return DKMac::clipboardText(); }
void removeFile(const std::string& path) { std::remove(path.c_str()); }
bool readTextFile(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}
void openExplorerSelect(const std::string& file) { DKMac::revealInFinder(file); }
// arrasto no Mac e DKMac::beginFileDrag direto no onMotion (precisa da view)

#else // nem Windows nem macOS - stubs pra compilar fora deles

std::string envUtf8(const char* name)
{
    const char* v = std::getenv(name);
    return v != nullptr ? v : "";
}
bool fileExists(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    return f.good();
}
void ensureDir(const std::string&) {}
std::string moduleDir() { return std::string(); }
bool spawnDetached(const std::string&, const std::vector<std::string>&) { return false; }
std::string clipboardText(void*) { return std::string(); }
void removeFile(const std::string& path) { std::remove(path.c_str()); }
bool readTextFile(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}
void openExplorerSelect(const std::string&) {}
bool oleDragFile(const std::string&) { return false; }

#endif

// ---------------------------------------------------------------- caminhos

// Base onde mora a pasta DKSecretLink (motor + status.txt):
// Windows: %LOCALAPPDATA% | macOS: ~/Library/Application Support
std::string appSupportBaseDir()
{
#ifdef __APPLE__
    const std::string home = envUtf8("HOME");
    if (home.empty()) return std::string();
    return joinPath(joinPath(home, "Library"), "Application Support");
#else
    std::string dir = envUtf8("LOCALAPPDATA");
    if (dir.empty()) {
        const std::string home = envUtf8("USERPROFILE");
        if (!home.empty()) dir = joinPath(joinPath(home, "AppData"), "Local");
    }
    return dir;
#endif
}

std::string statusFilePath()
{
    return joinPath(joinPath(appSupportBaseDir(), "DKSecretLink"), "status.txt");
}

std::string outDirPath()
{
    std::string home = envUtf8("USERPROFILE");
    if (home.empty()) home = envUtf8("HOME");
    return joinPath(joinPath(home, "Downloads"), "DK Secret Link");
}

#ifdef _WIN32
const char* kEngineName = "dksecretlink-engine.exe";
#else
const char* kEngineName = "dksecretlink-engine";
#endif

std::string findEngine()
{
    std::vector<std::string> candidates;
    candidates.push_back(joinPath(joinPath(appSupportBaseDir(), "DKSecretLink"), kEngineName));
#ifdef _WIN32
    const std::string programData = envUtf8("ProgramData");
    if (!programData.empty())
        candidates.push_back(joinPath(joinPath(programData, "DKSecretLink"), kEngineName));
#endif
    const std::string modDir = moduleDir();
    if (!modDir.empty()) {
        candidates.push_back(joinPath(modDir, kEngineName)); // do lado do binario
        // raiz do bundle (Contents/x86_64-win ou Contents/MacOS -> sobe 2 niveis)
        const std::string bundle = dirName(dirName(modDir));
        if (!bundle.empty()) candidates.push_back(joinPath(bundle, kEngineName));
#ifdef __APPLE__
        // do lado do bundle .vst3/.component (pasta que contem o bundle)
        const std::string besideBundle = dirName(bundle);
        if (!besideBundle.empty()) candidates.push_back(joinPath(besideBundle, kEngineName));
#endif
    }
    for (const std::string& c : candidates)
        if (fileExists(c)) return c;
    return std::string();
}

} // namespace

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::Color;

class DKSecretLinkUI : public UI
{
public:
    DKSecretLinkUI()
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT),
          fMode(kIdle), fFocused(true), fProgress(-1.0f),
          fLogoPressed(false), fLogoDragged(false), fPressX(0), fPressY(0),
          fEditProgrammatic(false), fInitialFocusDone(false), fUpdateSpawned(false)
#ifdef _WIN32
          , fLastClientW(0), fLastClientH(0), fEditScale(0.0f),
          fEdit(nullptr), fParent(nullptr),
          fOrigEditProc(nullptr), fOrigParentProc(nullptr),
          fEditFont(nullptr), fEditBrush(nullptr)
#elif defined(__APPLE__)
          , fMacField(nullptr)
#endif
    {
        loadSharedResources();
        setGeometryConstraints(420, 465, true); // redimensiona mantendo a proporcao
        // update NAO spawna aqui: ele espera o plugin ficar ocioso (uiIdle),
        // pra nunca competir com um download que o DK peca de cara.
        fOpenTime = std::chrono::steady_clock::now();
    }

    ~DKSecretLinkUI() override
    {
#if defined(_WIN32) || defined(__APPLE__)
        destroyEditControl();
#endif
    }

protected:
    // ------------------------------------------------------------ desenho

    void onNanoDisplay() override
    {
        const float w = float(getWidth());
        const float h = float(getHeight());
        const float scale = w / float(DISTRHO_UI_DEFAULT_WIDTH);

        // fundo preto puro, pra logo emendar sem costura
        beginPath(); rect(0, 0, w, h); fillColor(Color(0, 0, 0)); fill(); closePath();

        const float margin = 24 * scale;
        const float barH = 46 * scale;
        const float barY = h - 30 * scale - barH;
        const float barX = margin;
        const float barW = w - margin * 2;

        // logo pequena, tamanho de logo mesmo, centrada acima da barra
        // (v1.0.1 ela tinha ~510px e dominava a tela; agora ~140px)
        if (!fLogo.isValid())
            fLogo = createImageFromMemory(kLogoAiJpeg, uint(kLogoAiJpegSize), 0);
        if (fLogo.isValid()) {
            const float regionH = barY - 34 * scale;
            const float side = 140 * scale;
            const float lx = (w - side) * 0.5f;
            const float ly = (regionH - side) * 0.5f;
            beginPath(); rect(lx, ly, side, side);
            fillPaint(imagePattern(lx, ly, side, side, 0.0f, fLogo, 1.0f));
            fill(); closePath();
        }

        // textinhos discretos embaixo, pedidos pelo DK: DK Secret + Versao 1.0
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(12.5f * scale);
        textLetterSpacing(1.5f * scale);
        fillColor(Color(255, 255, 255, 0.38f));
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        text(margin, h - 13 * scale, "DK Secret", nullptr);
        textAlign(ALIGN_RIGHT | ALIGN_MIDDLE);
        text(w - margin, h - 13 * scale, "Vers\xc3\xa3o 1.0", nullptr);
        textLetterSpacing(0.0f);

        // status pequeno acima da barra (so quando tem algo pra dizer)
        if (!fStatus.empty()) {
            fontFace(NANOVG_DEJAVU_SANS_TTF);
            fontSize(14 * scale);
            textAlign(ALIGN_LEFT | ALIGN_BOTTOM);
            fillColor(fMode == kError ? Color(235, 90, 100) : Color(165, 165, 170));
            text(barX + 2 * scale, barY - 8 * scale, fitText(fStatus, barW - 4 * scale, true).c_str(), nullptr);
        }

        // barra do link
        beginPath(); roundedRect(barX, barY, barW, barH, 10 * scale);
        fillColor(Color(17, 17, 20)); fill();
        strokeColor(fFocused ? Color(200, 30, 45) : Color(58, 58, 64));
        strokeWidth((fFocused ? 1.6f : 1.2f) * scale);
        stroke(); closePath();

        // Com o EDIT nativo criado, quem mostra o texto e o cursor e ele;
        // o desenho aqui embaixo e so o fundo/borda da barrinha.
        if (!hasEditControl()) {
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(16 * scale);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        const float textX = barX + 15 * scale;
        const float textY = barY + barH * 0.5f;
        const float textAvail = barW - 30 * scale;

        std::string shown;
        bool placeholder = false;
        if (fMode == kDone && !fFile.empty()) {
            shown = baseName(fFile);
        } else if (!fText.empty()) {
            shown = fText;
        } else {
            shown = "cola o link do YouTube e aperta Enter";
            placeholder = true;
        }
        const std::string fitted = fitText(shown, textAvail, false);
        fillColor(placeholder ? Color(105, 105, 112) : Color(242, 242, 242));
        const float advance = text(textX, textY, fitted.c_str(), nullptr);

        // cursor piscando
        if (fFocused && fMode == kIdle) {
            const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            if ((ms / 530) % 2 == 0) {
                const float cx = placeholder ? textX : std::min(advance + 2 * scale, barX + barW - 12 * scale);
                beginPath(); rect(cx, textY - 10 * scale, 1.6f * scale, 20 * scale);
                fillColor(Color(235, 40, 55)); fill(); closePath();
            }
        }
        } // !hasEditControl()

        // linhazinha vermelha de progresso embaixo da barra
        if (fMode == kWorking) {
            const float lineY = barY + barH + 9 * scale;
            beginPath(); roundedRect(barX, lineY, barW, 3 * scale, 1.5f * scale);
            fillColor(Color(45, 45, 50)); fill(); closePath();
            if (fProgress >= 0.0f) {
                const float pw = barW * std::min(fProgress, 100.0f) / 100.0f;
                if (pw > 0.0f) {
                    beginPath(); roundedRect(barX, lineY, std::max(pw, 3 * scale), 3 * scale, 1.5f * scale);
                    fillColor(Color(230, 25, 40)); fill(); closePath();
                }
            }
        }
    }

    // ------------------------------------------------------------ mouse

    bool onMouse(const MouseEvent& ev) override
    {
        if (ev.button != 1) return false;
        const double x = ev.pos.getX(), y = ev.pos.getY();
        if (ev.press) {
            if (inBar(x, y)) {
                fFocused = true;
                if (fMode == kDone) resetToIdle();
                else if (fMode == kError) { fMode = kIdle; fStatus.clear(); } // mantem o link pra corrigir
                focusEditControl();
                repaint();
                return true;
            }
            // area preta acima da barra: com arquivo pronto, qualquer
            // ponto dela arrasta pra playlist (a logo e pequena demais
            // pra ser o unico alvo); sem arquivo, clicar aqui so devolve
            // o foco pra barrinha, pra digitar/colar sem cacar o clique.
            if (fMode == kDone && !fFile.empty()) {
                fLogoPressed = true;
                fLogoDragged = false;
                fPressX = x; fPressY = y;
            } else if (fMode != kWorking) {
                fFocused = true;
                focusEditControl();
            }
            repaint();
            return true;
        }
        // release
        if (fLogoPressed) {
            const bool wasDrag = fLogoDragged;
            fLogoPressed = false;
            fLogoDragged = false;
            if (!wasDrag && fMode == kDone && !fFile.empty())
                openExplorerSelect(fFile); // clique simples: mostra no Explorer
            return true;
        }
        return false;
    }

    bool onMotion(const MotionEvent& ev) override
    {
        if (!fLogoPressed || fLogoDragged) return false;
        const double dx = ev.pos.getX() - fPressX;
        const double dy = ev.pos.getY() - fPressY;
        if (dx * dx + dy * dy < 36.0) return true; // ainda e clique, nao arrasto
        fLogoDragged = true;
        fLogoPressed = false;
#ifdef __APPLE__
        // NSDraggingSession a partir do evento de mouse atual; as
        // coordenadas do DPF sao pixels, a camada Mac converte pra points.
        DKMac::beginFileDrag(
            reinterpret_cast<void*>(getWindow().getNativeWindowHandle()),
            fFile, ev.pos.getX(), ev.pos.getY(), getWindow().getScaleFactor());
#else
        // DoDragDrop bloqueia ate soltar; e assim mesmo que o OLE funciona.
        oleDragFile(fFile);
#endif
        repaint();
        return true;
    }

    // ------------------------------------------------------------ teclado

    bool onKeyboard(const KeyboardEvent& ev) override
    {
        if (!ev.press) return false;
        bool ctrl = (ev.mod & DGL_NAMESPACE::kModifierControl) != 0;
#ifdef __APPLE__
        // No Mac o "colar" e Cmd+V (Command = kModifierSuper). Isto aqui
        // e so a rede de seguranca quando o campo nativo nao esta focado;
        // focado, quem cola e o proprio NSTextField.
        ctrl = ctrl || (ev.mod & DGL_NAMESPACE::kModifierSuper) != 0;
#endif

        if (ctrl && (ev.key == 'v' || ev.key == 'V')) { pasteFromClipboard(); return true; }
        if (ctrl && (ev.key == 'u' || ev.key == 'U')) {
            if (fMode != kWorking) { resetToIdle(); repaint(); }
            return true;
        }
        if (ev.key == DGL_NAMESPACE::kKeyEnter || ev.key == DGL_NAMESPACE::kKeyPadEnter) {
            if (fMode != kWorking) startGrab();
            return true;
        }
        if (ev.key == DGL_NAMESPACE::kKeyBackspace) {
            if (fMode == kDone) resetToIdle();
            else if (fMode == kError) { fMode = kIdle; fStatus.clear(); eraseLastUtf8(); }
            else if (fMode == kIdle) eraseLastUtf8();
            setEditText(fText);
            repaint();
            return true;
        }
        if (ev.key == DGL_NAMESPACE::kKeyEscape) {
            if (fMode != kWorking) { resetToIdle(); repaint(); }
            return true;
        }
        return false;
    }

    bool onCharacterInput(const CharacterInputEvent& ev) override
    {
        if (ev.character < 0x20 || ev.character == 0x7F) return false; // controle vai no onKeyboard
        if ((ev.mod & DGL_NAMESPACE::kModifierControl) != 0) return false;
#ifdef __APPLE__
        if ((ev.mod & DGL_NAMESPACE::kModifierSuper) != 0) return false; // Cmd+letra nao digita
#endif
        if (fMode == kWorking) return true;
        if (fMode == kDone) resetToIdle();
        else if (fMode == kError) { fMode = kIdle; fStatus.clear(); } // corrige o link sem perder
        fFocused = true;
        if (ev.string[0] != '\0') fText += ev.string;
        setEditText(fText);
        repaint();
        return true;
    }

    // ------------------------------------------------------------ idle / polling

    void onResize(const ResizeEvent& ev) override
    {
        Widget::onResize(ev);
        ensureEditControl(); // reposiciona o EDIT na barrinha
    }

    void uiIdle() override
    {
        ensureEditControl(); // cria na primeira chance e mantem posicao/foco inicial
        const auto now = std::chrono::steady_clock::now();
        if (!fUpdateSpawned && fMode != kWorking
            && now - fOpenTime > std::chrono::seconds(30)) {
            fUpdateSpawned = true;
            spawnUpdateOnce(); // ocioso ha 30s: ai sim, checa update do motor
        }
        if (fMode == kWorking) {
            if (now - fLastPoll >= std::chrono::milliseconds(200)) {
                fLastPoll = now;
                pollStatus();
            }
            if (now - fGrabStart > std::chrono::minutes(30)) {
                fMode = kError;
                fStatus = "demorou demais — tenta de novo";
                setEditReadOnly(false);
                repaint();
            }
        } else if (fFocused && fMode == kIdle && !hasEditControl()) {
            // repinta pro cursor piscar
            if (now - fLastPoll >= std::chrono::milliseconds(260)) {
                fLastPoll = now;
                repaint();
            }
        }
    }

private:
    enum Mode { kIdle, kWorking, kDone, kError };

    bool inBar(double x, double y) const
    {
        const float w = float(getWidth()), h = float(getHeight());
        const float scale = w / float(DISTRHO_UI_DEFAULT_WIDTH);
        const float barH = 46 * scale;
        const float barY = h - 30 * scale - barH;
        return x >= 24 * scale && x <= w - 24 * scale && y >= barY && y <= barY + barH;
    }

    // corta o texto pra caber: keepHead=true mantem o comeco, senao mantem o fim (URL)
    std::string fitText(const std::string& s, float avail, bool keepHead)
    {
        DGL_NAMESPACE::Rectangle<float> bounds;
        if (textBounds(0, 0, s.c_str(), nullptr, bounds) <= avail) return s;
        std::string t = s;
        while (!t.empty()) {
            if (keepHead) {
                std::size_t n = t.size() - 1;
                while (n > 0 && (static_cast<unsigned char>(t[n]) & 0xC0) == 0x80) --n;
                t.resize(n);
                if (textBounds(0, 0, (t + "…").c_str(), nullptr, bounds) <= avail) return t + "…";
            } else {
                std::size_t n = 1;
                while (n < t.size() && (static_cast<unsigned char>(t[n]) & 0xC0) == 0x80) ++n;
                t.erase(0, n);
                if (textBounds(0, 0, ("…" + t).c_str(), nullptr, bounds) <= avail) return "…" + t;
            }
        }
        return t;
    }

    void eraseLastUtf8()
    {
        if (fText.empty()) return;
        std::size_t n = fText.size() - 1;
        while (n > 0 && (static_cast<unsigned char>(fText[n]) & 0xC0) == 0x80) --n;
        fText.resize(n);
    }

    void resetToIdle()
    {
        fMode = kIdle;
        fText.clear();
        fStatus.clear();
        fFile.clear();
        fProgress = -1.0f;
        setEditText("");
        setEditReadOnly(false);
    }

    void pasteFromClipboard()
    {
        if (fMode == kWorking) return;
#ifdef _WIN32
        const HWND hwnd = reinterpret_cast<HWND>(getWindow().getNativeWindowHandle());
        std::string clip = clipboardText(hwnd);
#else
        std::string clip = clipboardText(nullptr);
#endif
        // primeira linha, sem aspas em volta
        clip = trim(clip.substr(0, clip.find_first_of("\r\n")));
        if (clip.size() >= 2 && clip.front() == '"' && clip.back() == '"')
            clip = trim(clip.substr(1, clip.size() - 2));
        if (clip.empty()) return;
        if (fMode == kDone || fMode == kError) resetToIdle();
        fFocused = true;
        if (looksLikeYouTube(clip) || fText.empty() || looksLikeYouTube(fText))
            fText = clip;      // colou link: substitui
        else
            fText += clip;     // texto comum: acrescenta
        setEditText(fText);
        focusEditControl();
        repaint();
    }

    void startGrab()
    {
        if (fMode == kWorking) return;
        syncTextFromEdit();
        if (fMode == kDone && trim(fText) == baseName(fFile))
            return; // Enter com o nome do arquivo pronto na barra: nada a baixar
        if (trim(fText).empty()) {
            // Enter com a barra vazia e link do YouTube copiado: cola e baixa
            pasteFromClipboard();
            if (!looksLikeYouTube(fText)) return;
        }
        const std::string url = trim(fText);
        if (!looksLikeYouTube(url)) {
            fMode = kError;
            fStatus = "isso não parece um link do YouTube";
            repaint();
            return;
        }
        const std::string engine = findEngine();
        if (engine.empty()) {
            fMode = kError;
            fStatus = "motor não encontrado — reinstala pelo instalador";
            repaint();
            return;
        }
        const std::string outDir = outDirPath();
        const std::string status = statusFilePath();
        ensureDir(outDir);
        ensureDir(dirName(status));
        removeFile(status); // apaga status velho pra nao ler "pronto" antigo

        if (!spawnDetached(engine, { "grab", url, outDir, status })) {
            fMode = kError;
            fStatus = "não consegui chamar o motor — tenta de novo";
            repaint();
            return;
        }
        fMode = kWorking;
        fProgress = -1.0f;
        fStatus = "baixando…";
        fFile.clear();
        setEditReadOnly(true); // link fica visivel, sem editar no meio do download
        fGrabStart = std::chrono::steady_clock::now();
        fLastPoll = fGrabStart;
        repaint();
    }

    void pollStatus()
    {
        std::string content;
        if (!readTextFile(statusFilePath(), content)) return;
        std::istringstream in(content);
        std::string state, message, file, bpm, key;
        float progress = -1.0f;
        std::string line;
        while (std::getline(in, line)) {
            line = trim(line);
            const std::size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string k = toLower(trim(line.substr(0, eq)));
            const std::string v = trim(line.substr(eq + 1));
            if (k == "state") state = toLower(v);
            else if (k == "message") message = v;
            else if (k == "file") file = v;
            else if (k == "bpm") bpm = v;
            else if (k == "key") key = v;
            else if (k == "progress") progress = std::strtof(v.c_str(), nullptr);
        }

        bool changed = false;
        if (progress >= 0.0f && progress != fProgress) {
            fProgress = std::min(progress, 100.0f);
            changed = true;
        }
        if (!message.empty() && message != fStatus
            && state.find("done") == std::string::npos
            && state.find("error") == std::string::npos
            && state.find("fail") == std::string::npos) {
            fStatus = message;
            changed = true;
        }

        const bool isDone = state == "done" || state == "complete" || state == "completed"
            || state == "finished" || state == "ok" || state == "success";
        const bool isError = state.find("error") != std::string::npos
            || state.find("fail") != std::string::npos;

        if (isDone) {
            fMode = kDone;
            fFile = file;
            fProgress = 100.0f;
            std::string s = "pronto";
            if (!bpm.empty()) s += " · " + bpm + " BPM";
            if (!key.empty()) s += " · " + key;
            s += " — arrasta a logo pra playlist";
            fStatus = s;
            setEditReadOnly(false);
            if (!fFile.empty()) setEditText(baseName(fFile));
            changed = true;
        } else if (isError) {
            fMode = kError;
            fStatus = message.empty() ? "deu erro — tenta de novo" : message;
            setEditReadOnly(false); // link continua na barra pra corrigir/tentar de novo
            changed = true;
        }
        if (changed) repaint();
    }

    // ------------------------------------------- EDIT nativo (foco no FL)
    //
    // A barrinha desenhada nao recebia teclas dentro do FL Studio: o host
    // mantem o foco de teclado e trata as teclas como atalhos dele. Um EDIT
    // filho de verdade pega o foco ao clicar (e ao abrir o plugin), digita,
    // cola com Ctrl+V nativo e avisa Enter/Esc pela subclass abaixo.

    bool hasEditControl() const
    {
#ifdef _WIN32
        return fEdit != nullptr && IsWindow(fEdit);
#elif defined(__APPLE__)
        return DKMac::textFieldIsAttached(
            fMacField,
            reinterpret_cast<void*>(getWindow().getNativeWindowHandle()));
#else
        return false;
#endif
    }

    void ensureEditControl()
    {
#ifdef _WIN32
        const HWND parent = reinterpret_cast<HWND>(getWindow().getNativeWindowHandle());
        if (parent == nullptr || !IsWindow(parent)) return;

        if (fEdit != nullptr && IsWindow(fEdit) && fParent == parent) {
            RECT rc{};
            GetClientRect(parent, &rc);
            if (rc.right != fLastClientW || rc.bottom != fLastClientH)
                layoutEditControl();
            if (!fInitialFocusDone && IsWindowVisible(parent)) {
                SetFocus(fEdit);
                fInitialFocusDone = true;
            }
            return;
        }

        // janela nova (ou recriada pelo host): limpa restos e cria do zero
        destroyEditControl();
        fParent = parent;

        if (fEditBrush == nullptr)
            fEditBrush = CreateSolidBrush(RGB(17, 17, 20));

        // subclass da janela pai so pra pintar o EDIT de escuro
        // (WM_CTLCOLOREDIT vai pro pai) e receber EN_CHANGE/foco.
        // Todo o resto e repassado pro procedimento original do DPF.
        SetPropW(parent, kSelfProp, this);
        fOrigParentProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
            parent, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&parentProc)));

        HMODULE mod = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                               | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&moduleDir), &mod);

        fEdit = CreateWindowExW(0, L"EDIT", L"",
                                WS_CHILD | WS_VISIBLE | ES_LEFT | ES_AUTOHSCROLL,
                                0, 0, 10, 10, parent,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(0xD51)),
                                mod, nullptr);
        if (fEdit == nullptr) {
            // sem EDIT, volta pro desenho antigo (digitar pode nao funcionar no FL)
            destroyEditControl();
            return;
        }
        SetWindowLongPtrW(fEdit, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        fOrigEditProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
            fEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&editProc)));
        SendMessageW(fEdit, EM_LIMITTEXT, 2048, 0);
#ifndef EM_SETCUEBANNER
# define EM_SETCUEBANNER 0x1501
#endif
        SendMessageW(fEdit, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(L"cola o link do YouTube e aperta Enter"));
        if (!fText.empty()) setEditText(fText);
        if (fMode == kWorking) setEditReadOnly(true);
        layoutEditControl();
        ShowWindow(fEdit, SW_SHOW);
        if (IsWindowVisible(parent)) {
            SetFocus(fEdit); // ja abre pronto pra colar
            fInitialFocusDone = true;
        }
        repaint();
#elif defined(__APPLE__)
        void* parent = reinterpret_cast<void*>(getWindow().getNativeWindowHandle());
        if (parent == nullptr) return;

        if (DKMac::textFieldIsAttached(fMacField, parent)) {
            DKMac::layoutTextField(fMacField); // barato: so mexe se mudou
            if (!fInitialFocusDone) {
                // Ja abre pronto pra colar, sem roubar a janela do FL:
                // so first responder; janela key e no clique da pessoa.
                DKMac::focusTextField(fMacField, false);
                fInitialFocusDone = true;
            }
            return;
        }

        // View nova (ou recriada pelo host): limpa restos e cria do zero.
        destroyEditControl();
        fInitialFocusDone = false;

        DKMac::TextFieldCallbacks callbacks;
        callbacks.context = this;
        callbacks.onTextChanged = &macOnTextChanged;
        callbacks.onEnter = &macOnEnter;
        callbacks.onEscape = &macOnEscape;
        callbacks.onRightClickPaste = &macOnRightClickPaste;
        callbacks.onFocusChanged = &macOnFocusChanged;
        callbacks.onMouseDown = &macOnMouseDown;
        callbacks.onWillPaste = &macOnWillPaste;
        fMacField = DKMac::createTextField(parent, callbacks);
        if (fMacField == nullptr) return; // sem campo, volta pro desenho antigo
        if (!fText.empty()) setEditText(fText);
        if (fMode == kWorking) setEditReadOnly(true);
        DKMac::focusTextField(fMacField, false);
        fInitialFocusDone = true;
        repaint();
#endif
    }

    void layoutEditControl()
    {
#ifdef _WIN32
        if (fEdit == nullptr || fParent == nullptr || !IsWindow(fEdit)) return;
        RECT rc{};
        if (!GetClientRect(fParent, &rc)) return;
        const int cw = rc.right - rc.left;
        const int ch = rc.bottom - rc.top;
        if (cw <= 0 || ch <= 0) return;
        fLastClientW = cw;
        fLastClientH = ch;

        // mesma geometria do desenho (560x620 logicos), em pixels reais
        const float scale = float(cw) / float(DISTRHO_UI_DEFAULT_WIDTH);
        const float margin = 24 * scale;
        const float barH = 46 * scale;
        const float barY = float(ch) - 30 * scale - barH;
        const float barX = margin;
        const float barW = float(cw) - margin * 2;
        // EDIT encaixado dentro da barrinha arredondada desenhada
        const int ex = int(barX + 13 * scale);
        const int ew = int(barW - 26 * scale);
        const int eh = int(24 * scale);
        const int ey = int(barY + (barH - float(eh)) * 0.5f);
        SetWindowPos(fEdit, HWND_TOP, ex, ey, std::max(ew, 10), std::max(eh, 10),
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);

        if (std::fabs(scale - fEditScale) > 0.01f) {
            fEditScale = scale;
            HFONT font = CreateFontW(-int(16 * scale + 0.5f), 0, 0, 0, FW_NORMAL,
                                     FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                                     L"Segoe UI");
            if (font != nullptr) {
                SendMessageW(fEdit, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
                if (fEditFont != nullptr) DeleteObject(fEditFont);
                fEditFont = font;
            }
        }
#elif defined(__APPLE__)
        // Mesma geometria do desenho, em points (bounds da NSView);
        // quem calcula e a camada Mac, que enxerga a view de verdade.
        DKMac::layoutTextField(fMacField);
#endif
    }

    void destroyEditControl()
    {
#ifdef _WIN32
        if (fParent != nullptr && IsWindow(fParent)) {
            if (fOrigParentProc != nullptr
                && reinterpret_cast<WNDPROC>(GetWindowLongPtrW(fParent, GWLP_WNDPROC)) == &parentProc)
                SetWindowLongPtrW(fParent, GWLP_WNDPROC,
                                  reinterpret_cast<LONG_PTR>(fOrigParentProc));
            RemovePropW(fParent, kSelfProp);
        }
        if (fEdit != nullptr && IsWindow(fEdit))
            DestroyWindow(fEdit);
        fEdit = nullptr;
        fParent = nullptr;
        fOrigEditProc = nullptr;
        fOrigParentProc = nullptr;
        fLastClientW = 0;
        fLastClientH = 0;
        fEditScale = 0.0f;
        if (fEditFont != nullptr) { DeleteObject(fEditFont); fEditFont = nullptr; }
        if (fEditBrush != nullptr) { DeleteObject(fEditBrush); fEditBrush = nullptr; }
#elif defined(__APPLE__)
        DKMac::destroyTextField(fMacField); // tira da superview, limpa delegate
        fMacField = nullptr;
#endif
    }

    void focusEditControl()
    {
#ifdef _WIN32
        if (hasEditControl()) SetFocus(fEdit);
#elif defined(__APPLE__)
        // Chamado de clique/paste da pessoa: pode tornar a janela key.
        DKMac::focusTextField(fMacField, true);
#endif
    }

    void setEditText(const std::string& text)
    {
#ifdef _WIN32
        if (!hasEditControl()) return;
        fEditProgrammatic = true;
        SetWindowTextW(fEdit, utf8ToWide(text).c_str());
        SendMessageW(fEdit, EM_SETSEL, WPARAM(text.size()), LPARAM(text.size()));
        fEditProgrammatic = false;
#elif defined(__APPLE__)
        fEditProgrammatic = true;
        DKMac::setTextFieldText(fMacField, text);
        fEditProgrammatic = false;
#else
        (void)text;
#endif
    }

    void setEditReadOnly(bool readOnly)
    {
#ifdef _WIN32
        if (hasEditControl())
            SendMessageW(fEdit, EM_SETREADONLY, readOnly ? TRUE : FALSE, 0);
#elif defined(__APPLE__)
        DKMac::setTextFieldReadOnly(fMacField, readOnly);
#else
        (void)readOnly;
#endif
    }

    void syncTextFromEdit()
    {
#ifdef _WIN32
        if (!hasEditControl()) return;
        const int n = GetWindowTextLengthW(fEdit);
        std::wstring w(std::size_t(std::max(n, 0)) + 1, L'\0');
        GetWindowTextW(fEdit, &w[0], n + 1);
        w.resize(std::size_t(std::max(n, 0)));
        fText = wideToUtf8(w);
#elif defined(__APPLE__)
        if (fMacField != nullptr)
            fText = DKMac::textFieldText(fMacField);
#endif
    }

    // eventos vindos do EDIT (chamados pelas subclasses)
    void onEditChanged()
    {
        if (fEditProgrammatic || fMode == kWorking) return;
        syncTextFromEdit();
#ifdef __APPLE__
        // Com o arquivo pronto a barra mostra o nome dele. No Windows o
        // clique/tecla/paste limpa antes de editar; no Mac, um Cmd+V que
        // venha pelo menu do host pode colar direto depois do nome.
        // Nesse caso o que vale e so o que foi colado/digitado.
        if (fMode == kDone && !fFile.empty()) {
            const std::string shownName = baseName(fFile);
            if (fText.size() > shownName.size()
                && fText.compare(0, shownName.size(), shownName) == 0) {
                fText = trim(fText.substr(shownName.size()));
                setEditText(fText);
            } else if (fText.size() < shownName.size()
                       && shownName.compare(0, fText.size(), fText) == 0
                       && !looksLikeYouTube(fText)) {
                fText.clear(); // apagou parte do nome: comeca do zero
                setEditText("");
            }
            // texto totalmente novo (selecionou tudo e colou): mantem
        }
#endif
        if (fMode == kDone || fMode == kError) {
            fMode = kIdle;
            fStatus.clear();
            fFile.clear();
            fProgress = -1.0f;
        }
        repaint();
    }

    void onEditEnter()
    {
        if (fMode != kWorking) startGrab();
    }

    void onEditEscape()
    {
        if (fMode == kWorking) return;
        syncTextFromEdit();
        if (!trim(fText).empty() || fMode != kIdle) {
            resetToIdle(); // primeiro Esc limpa a barra
            repaint();
        }
#ifdef _WIN32
        else if (fParent != nullptr && IsWindow(fParent)) {
            SetFocus(fParent); // barra ja vazia: devolve as teclas pro FL
        }
#elif defined(__APPLE__)
        else {
            DKMac::resignTextField(fMacField); // idem: teclas voltam pro FL
            fFocused = false;
            repaint();
        }
#endif
    }

    void onEditRightClickPaste()
    {
        if (fMode == kWorking) return;
        pasteFromClipboard(); // botao direito na barra = colar o link
    }

#ifdef __APPLE__
    // Pontes dos callbacks do NSTextField (DKSecretLinkMac.hpp) pra ca.
    // A logica e a mesma do EDIT do Windows: onEditChanged/Enter/Escape/
    // RightClickPaste compartilhados.
    static void macOnTextChanged(void* context)
    {
        static_cast<DKSecretLinkUI*>(context)->onEditChanged();
    }
    static void macOnEnter(void* context)
    {
        static_cast<DKSecretLinkUI*>(context)->onEditEnter();
    }
    static void macOnEscape(void* context)
    {
        static_cast<DKSecretLinkUI*>(context)->onEditEscape();
    }
    static void macOnRightClickPaste(void* context)
    {
        static_cast<DKSecretLinkUI*>(context)->onEditRightClickPaste();
    }
    static void macOnFocusChanged(void* context, bool focused)
    {
        DKSecretLinkUI* self = static_cast<DKSecretLinkUI*>(context);
        self->fFocused = focused;
        self->repaint();
    }
    static void macOnMouseDown(void* context)
    {
        // Clique na barra com arquivo pronto limpa pra colar outro link;
        // com erro, mantem o link pra corrigir (igual clique no EDIT).
        DKSecretLinkUI* self = static_cast<DKSecretLinkUI*>(context);
        if (self->fMode == kDone) self->resetToIdle();
        else if (self->fMode == kError) { self->fMode = kIdle; self->fStatus.clear(); }
        self->fFocused = true;
        self->repaint();
    }
    static void macOnWillPaste(void* context)
    {
        // Cmd+V com arquivo pronto: limpa o nome antes de colar.
        DKSecretLinkUI* self = static_cast<DKSecretLinkUI*>(context);
        if (self->fMode == kDone) self->resetToIdle();
    }
#endif

#ifdef _WIN32
    static constexpr const wchar_t* kSelfProp = L"DKSecretLinkUI";

    static LRESULT CALLBACK editProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto* self = reinterpret_cast<DKSecretLinkUI*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (self == nullptr || self->fOrigEditProc == nullptr)
            return DefWindowProcW(hwnd, msg, wp, lp);
        const WNDPROC orig = self->fOrigEditProc;

        switch (msg) {
        case WM_KEYDOWN:
            if (wp == VK_RETURN) { self->onEditEnter(); return 0; }
            if (wp == VK_ESCAPE) { self->onEditEscape(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) {
                if (wp == 'A') { // Ctrl+A seleciona tudo (EDIT sozinho nao faz)
                    SendMessageW(hwnd, EM_SETSEL, 0, -1);
                    return 0;
                }
                if (wp == 'U' && self->fMode != kWorking) {
                    self->resetToIdle();
                    self->repaint();
                    return 0;
                }
            }
            break;
        case WM_CHAR:
            if (wp == '\r' || wp == 0x1B) return 0; // sem o "bip" do Enter/Esc
            if (wp >= 0x20 && self->fMode == kDone)
                self->resetToIdle(); // digitou com o arquivo pronto: comeca do zero
            break;
        case WM_PASTE:
            if (self->fMode == kDone) self->resetToIdle();
            break;
        case WM_LBUTTONDOWN:
            if (self->fMode == kDone) self->resetToIdle(); // clique limpa pra colar outro
            break;
        case WM_RBUTTONDOWN:
            self->onEditRightClickPaste();
            return 0;
        case WM_CONTEXTMENU:
            return 0; // sem menu do Windows: botao direito ja colou
        default:
            break;
        }
        return CallWindowProcW(orig, hwnd, msg, wp, lp);
    }

    static LRESULT CALLBACK parentProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto* self = reinterpret_cast<DKSecretLinkUI*>(GetPropW(hwnd, kSelfProp));
        if (self == nullptr || self->fOrigParentProc == nullptr)
            return DefWindowProcW(hwnd, msg, wp, lp);
        const WNDPROC orig = self->fOrigParentProc;

        switch (msg) {
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: // EDIT somente-leitura pede cor como static
            if (reinterpret_cast<HWND>(lp) == self->fEdit) {
                const HDC dc = reinterpret_cast<HDC>(wp);
                SetTextColor(dc, RGB(242, 242, 242));
                SetBkColor(dc, RGB(17, 17, 20));
                return reinterpret_cast<LRESULT>(self->fEditBrush);
            }
            break;
        case WM_COMMAND:
            if (reinterpret_cast<HWND>(lp) == self->fEdit) {
                switch (HIWORD(wp)) {
                case EN_CHANGE:    self->onEditChanged(); break;
                case EN_SETFOCUS:  self->fFocused = true;  self->repaint(); break;
                case EN_KILLFOCUS: self->fFocused = false; self->repaint(); break;
                default: break;
                }
                return 0;
            }
            break;
        case WM_SIZE: {
            const LRESULT r = CallWindowProcW(orig, hwnd, msg, wp, lp);
            self->layoutEditControl();
            return r;
        }
        case WM_DESTROY: {
            const LRESULT r = CallWindowProcW(orig, hwnd, msg, wp, lp);
            // a janela morreu: EDIT filho foi junto, nao tocar nos handles
            self->fEdit = nullptr;
            self->fParent = nullptr;
            self->fOrigEditProc = nullptr;
            self->fOrigParentProc = nullptr;
            self->fLastClientW = 0;
            self->fLastClientH = 0;
            self->fEditScale = 0.0f;
            self->fInitialFocusDone = false;
            return r;
        }
        default:
            break;
        }
        return CallWindowProcW(orig, hwnd, msg, wp, lp);
    }
#endif

    static void spawnUpdateOnce()
    {
        static bool done = false; // uma vez por processo; o motor se limita sozinho
        if (done) return;
        done = true;
        const std::string engine = findEngine();
        if (!engine.empty())
            spawnDetached(engine, { "update" });
    }

    Mode fMode;
    bool fFocused;
    float fProgress;
    std::string fText;
    std::string fStatus;
    std::string fFile;
    bool fLogoPressed;
    bool fLogoDragged;
    double fPressX, fPressY;
    std::chrono::steady_clock::time_point fGrabStart;
    std::chrono::steady_clock::time_point fLastPoll;
    DGL_NAMESPACE::NanoImage fLogo;
    bool fEditProgrammatic;
    bool fInitialFocusDone;
    bool fUpdateSpawned;
    std::chrono::steady_clock::time_point fOpenTime;
#ifdef _WIN32
    int fLastClientW, fLastClientH;
    float fEditScale;
    HWND fEdit;
    HWND fParent;
    WNDPROC fOrigEditProc;
    WNDPROC fOrigParentProc;
    HFONT fEditFont;
    HBRUSH fEditBrush;
#elif defined(__APPLE__)
    void* fMacField; // handle opaco do NSTextField (DKSecretLinkMac.hpp)
#endif

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DKSecretLinkUI)
};

UI* createUI() { return new DKSecretLinkUI(); }

END_NAMESPACE_DISTRHO
