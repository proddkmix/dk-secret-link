// DK Secret Link 愛 — instalador (Windows x64, mingw-w64, cross-compilado do Linux)
// Embute 4 payloads como RCDATA (ver build.sh / payload.rc gerado):
//   101 DKSecretLink.vst3        -> %CommonProgramFiles%\VST3\DKSecretLink.vst3
//   102 dksecretlink-engine.exe  -> %LOCALAPPDATA%\DKSecretLink\
//   103 yt-dlp.exe               -> %LOCALAPPDATA%\DKSecretLink\
//   104 ffmpeg.exe               -> %LOCALAPPDATA%\DKSecretLink\
// Manifesto embutido pede requireAdministrator (UAC) — ver installer.manifest.
// Sem escrita no registro (sem entrada de desinstalação; pra remover, apagar
// o .vst3 da pasta VST3 e a pasta %LOCALAPPDATA%\DKSecretLink).

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <string>
#include <vector>

#ifndef DKSL_VERSION
#define DKSL_VERSION "1.0.2"
#endif
#ifndef DKSL_BUILD_DATE
#define DKSL_BUILD_DATE "desconhecida"
#endif
#ifndef DKSL_PLACEHOLDER
#define DKSL_PLACEHOLDER 0
#endif

static const wchar_t *kTitle = L"DK Secret Link 愛 — Instalador";

static std::wstring Widen(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    return w;
}

static std::wstring KnownFolder(REFKNOWNFOLDERID id, const wchar_t *envFallback,
                                const wchar_t *hardFallback) {
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) {
        std::wstring s(p);
        CoTaskMemFree(p);
        return s;
    }
    wchar_t buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(envFallback, buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return std::wstring(buf);
    return hardFallback;
}

// Cria todos os diretórios do caminho (equivalente a mkdir -p).
static bool EnsureDir(const std::wstring &path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES) return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
    size_t pos = path.find_last_of(L"\\/");
    if (pos != std::wstring::npos && pos > 2) {  // não sobe além de "C:\"
        if (!EnsureDir(path.substr(0, pos))) return false;
    }
    if (CreateDirectoryW(path.c_str(), nullptr)) return true;
    if (GetLastError() == ERROR_ALREADY_EXISTS) return true;
    attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static std::wstring LastErrorText(DWORD err) {
    wchar_t *msg = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                 FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, err, MAKELANGID(LANG_PORTUGUESE, SUBLANG_PORTUGUESE_BRAZILIAN),
                             reinterpret_cast<LPWSTR>(&msg), 0, nullptr);
    std::wstring s = (n && msg) ? std::wstring(msg, n) : L"erro desconhecido";
    if (msg) LocalFree(msg);
    while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n' || s.back() == L' ')) s.pop_back();
    return s + L" (código " + std::to_wstring(err) + L")";
}

// Extrai um recurso RCDATA para destPath, sobrescrevendo (upgrade).
// Escreve num temporário ao lado e move por cima: se o destino estiver
// travado (ex.: FL Studio aberto com o plugin carregado), o move falha
// sem corromper o arquivo atual, e o chamador pode pedir pra fechar e repetir.
static bool ExtractResource(int resourceId, const std::wstring &destPath, DWORD &errOut) {
    errOut = 0;
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (!res) { errOut = GetLastError(); return false; }
    HGLOBAL loaded = LoadResource(nullptr, res);
    DWORD size = SizeofResource(nullptr, res);
    const void *data = loaded ? LockResource(loaded) : nullptr;
    if (!data || size == 0) { errOut = GetLastError(); return false; }

    std::wstring tmpPath = destPath + L".tmp-dksl";
    HANDLE f = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) { errOut = GetLastError(); return false; }
    const BYTE *bytes = static_cast<const BYTE *>(data);
    DWORD remaining = size;
    bool ok = true;
    while (remaining > 0) {
        DWORD chunk = remaining > (1u << 20) ? (1u << 20) : remaining;
        DWORD written = 0;
        if (!WriteFile(f, bytes, chunk, &written, nullptr) || written == 0) {
            errOut = GetLastError();
            ok = false;
            break;
        }
        bytes += written;
        remaining -= written;
    }
    if (ok && !FlushFileBuffers(f)) { errOut = GetLastError(); ok = false; }
    CloseHandle(f);
    if (!ok) { DeleteFileW(tmpPath.c_str()); return false; }

    if (!MoveFileExW(tmpPath.c_str(), destPath.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        errOut = GetLastError();
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    return true;
}

static bool WriteTextFile(const std::wstring &path, const std::string &utf8, DWORD &errOut) {
    errOut = 0;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) { errOut = GetLastError(); return false; }
    DWORD written = 0;
    bool ok = WriteFile(f, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr) &&
              written == utf8.size();
    if (!ok) errOut = GetLastError();
    CloseHandle(f);
    return ok;
}

struct Item {
    int resourceId;
    std::wstring destPath;
    const wchar_t *label;
    const wchar_t *lockHint;
};

// Tenta instalar um item; em erro, mostra MessageBox PT-BR com Repetir/Cancelar.
static bool InstallItem(const Item &item) {
    for (;;) {
        DWORD err = 0;
        if (ExtractResource(item.resourceId, item.destPath, err)) return true;
        std::wstring msg = L"Não consegui instalar " + std::wstring(item.label) + L":\n" +
                           item.destPath + L"\n\n" + LastErrorText(err) + L"\n\n" +
                           item.lockHint +
                           L"\n\nFeche o programa e clique em Repetir, ou Cancelar pra sair sem terminar.";
        int r = MessageBoxW(nullptr, msg.c_str(), kTitle,
                            MB_RETRYCANCEL | MB_ICONERROR | MB_DEFBUTTON1);
        if (r != IDRETRY) return false;
    }
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    // Build placeholder: avisa e sai sem instalar. O código de instalação
    // abaixo continua compilado/linkado pra build de teste validar tudo.
    if (DKSL_PLACEHOLDER) {
        MessageBoxW(nullptr,
                L"Esta é uma build de TESTE (placeholder) do instalador do DK Secret Link 愛.\n\n"
                L"Ela foi compilada só pra validar o instalador antes do plugin/engine ficarem prontos "
                L"e NÃO instala nada.\n\n"
                L"Rode installer/build.sh (modo release) com o DKSecretLink.vst3 e o "
                L"dksecretlink-engine.exe reais pra gerar o instalador de verdade.",
                kTitle, MB_OK | MB_ICONWARNING);
        return 2;
    }
    std::wstring vst3Dir =
        KnownFolder(FOLDERID_ProgramFilesCommon, L"CommonProgramFiles",
                    L"C:\\Program Files\\Common Files") + L"\\VST3";
    std::wstring appDir =
        KnownFolder(FOLDERID_LocalAppData, L"LOCALAPPDATA", L"C:\\Users\\Public\\AppData\\Local") +
        L"\\DKSecretLink";

    std::wstring confirm =
        L"Instalar o DK Secret Link 愛 (versão " + Widen(DKSL_VERSION) + L")?\n\n"
        L"• Plugin VST3:\n    " + vst3Dir + L"\\DKSecretLink.vst3\n"
        L"• Engine + yt-dlp + ffmpeg:\n    " + appDir + L"\\\n\n"
        L"Se já tiver uma versão instalada, ela é substituída (upgrade).\n"
        L"Feche o FL Studio antes de continuar.";
    if (MessageBoxW(nullptr, confirm.c_str(), kTitle, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
        return 1;

    if (!EnsureDir(vst3Dir) || !EnsureDir(appDir)) {
        DWORD err = GetLastError();
        MessageBoxW(nullptr,
                    (L"Não consegui criar as pastas de instalação.\n\n" + LastErrorText(err) +
                     L"\n\nConfira se você aceitou o pedido de administrador (UAC) e tente de novo.")
                        .c_str(),
                    kTitle, MB_OK | MB_ICONERROR);
        return 1;
    }

    const wchar_t *flHint =
        L"Se o FL Studio estiver aberto, ele trava o arquivo do plugin. Feche o FL Studio por completo.";
    const wchar_t *appHint =
        L"Se o plugin estiver aberto no FL Studio, feche o FL Studio por completo.";

    std::vector<Item> items = {
        {101, vst3Dir + L"\\DKSecretLink.vst3", L"o plugin DKSecretLink.vst3", flHint},
        {102, appDir + L"\\dksecretlink-engine.exe", L"o engine (dksecretlink-engine.exe)", appHint},
        {103, appDir + L"\\yt-dlp.exe", L"o yt-dlp.exe", appHint},
        {104, appDir + L"\\ffmpeg.exe", L"o ffmpeg.exe", appHint},
    };
    for (const Item &item : items) {
        if (!InstallItem(item)) {
            MessageBoxW(nullptr,
                        L"Instalação cancelada / incompleta. Nada foi desinstalado; "
                        L"rode o instalador de novo quando puder.",
                        kTitle, MB_OK | MB_ICONWARNING);
            return 1;
        }
    }

    std::string versionTxt =
        "DK Secret Link \xE6\x84\x9B\n"
        "versao=" DKSL_VERSION "\n"
        "build=" DKSL_BUILD_DATE "\n"
        "plugin=DKSecretLink.vst3\n"
        "engine=dksecretlink-engine.exe\n"
        "yt-dlp=yt-dlp.exe\n"
        "ffmpeg=ffmpeg.exe\n";
    DWORD err = 0;
    WriteTextFile(appDir + L"\\version.txt", versionTxt, err);  // não-fatal se falhar

    MessageBoxW(nullptr,
                L"DK Secret Link 愛 instalado! 愛\n\n"
                L"Pra aparecer no FL Studio:\n"
                L"1. Abra o FL Studio.\n"
                L"2. Options > Manage plugins > Find installed plugins.\n"
                L"   Dica: desliga o \"Rescan plugins with errors\" pra scan rápido.\n"
                L"3. No Channel Rack, clica no + e adiciona o \"DK Secret Link\".\n\n"
                L"Cola o link do YouTube no plugin e arrasta o áudio pra dentro do FL. Bom som, DK!",
                kTitle, MB_OK | MB_ICONINFORMATION);
    return 0;
}
