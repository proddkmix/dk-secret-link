// DK Secret Link 愛 — engine helper for the FL Studio plugin.
//
// Lives beside yt-dlp(.exe) and ffmpeg(.exe) — on macOS ffmpeg may be
// absent, in which case /usr/bin/afconvert + m4a audio are used instead.
// Commands:
//   grab "<youtube-url>" "<outdir>" "<statusfile>"
//   update [--force]
//   analyze "<wav>"
//
// All strings are UTF-8 internally; on Windows wmain + wide APIs are used so
// paths/filenames with 愛 etc. survive.
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <regex>
#include <string>
#include <thread>
#include <vector>

#include "analysis.hpp"

namespace fs = std::filesystem;

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <limits.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>  // _NSGetExecutablePath
#endif

// ---------------------------------------------------------------- utilities
static std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) a++;
    while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}
static std::string toLower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}
static fs::path u8path(const std::string& s) { return fs::u8path(s); }
static std::string pathStr(const fs::path& p) { return p.u8string(); }

#ifdef _WIN32
static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
static std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
#endif

static fs::path exeDir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    if (n > 0) return fs::path(std::wstring(buf, n)).parent_path();
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);  // size includes the NUL
    if (size > 0) {
        std::vector<char> buf(size);
        if (_NSGetExecutablePath(buf.data(), &size) == 0) {
            // May be relative or a symlink: resolve so the helper tools
            // are looked up beside the real binary.
            char resolved[PATH_MAX];
            if (realpath(buf.data(), resolved) != nullptr)
                return fs::path(resolved).parent_path();
            return fs::path(buf.data()).parent_path();
        }
    }
#else
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) { buf[n] = '\0'; return fs::path(buf).parent_path(); }
#endif
    return fs::current_path();
}

// Path of a helper binary beside the exe, or empty if it is not there.
static std::string toolBesideExe(const std::string& base) {
#ifdef _WIN32
    std::string name = base + ".exe";
#else
    std::string name = base;
#endif
    fs::path beside = exeDir() / u8path(name);
    std::error_code ec;
    if (fs::exists(beside, ec)) return pathStr(beside);
    return "";
}

// Find a helper binary beside the exe first, then fall back to PATH lookup
// (bare name) — the fallback only matters for dev/test setups.
static std::string findTool(const std::string& base) {
    std::string beside = toolBesideExe(base);
    if (!beside.empty()) return beside;
#ifdef _WIN32
    return base + ".exe";
#else
    return base;
#endif
}

// Run a command, streaming merged stdout+stderr line by line to onLine.
// Returns exit code, or -1 if the process could not start.
static int runCmd(const std::vector<std::string>& argv,
                  const std::function<void(const std::string&)>& onLine) {
    if (argv.empty()) return -1;
    std::string pending;
    auto feed = [&](const char* data, size_t len) {
        pending.append(data, len);
        size_t pos;
        while ((pos = pending.find_first_of("\r\n")) != std::string::npos) {
            std::string line = pending.substr(0, pos);
            size_t skip = 1;
            if (pending[pos] == '\r' && pos + 1 < pending.size() && pending[pos + 1] == '\n')
                skip = 2;
            pending.erase(0, pos + skip);
            if (!line.empty() && onLine) onLine(line);
        }
    };
    auto flush = [&]() {
        if (!trim(pending).empty() && onLine) onLine(trim(pending));
        pending.clear();
    };
#ifdef _WIN32
    std::wstring cmdline;
    for (size_t i = 0; i < argv.size(); i++) {
        if (i) cmdline += L' ';
        std::wstring a = utf8ToWide(argv[i]);
        bool quote = a.empty() || a.find_first_of(L" \t\"") != std::wstring::npos;
        if (!quote) { cmdline += a; continue; }
        cmdline += L'"';
        for (size_t j = 0; j < a.size(); j++) {
            if (a[j] == L'"') cmdline += L"\\\"";
            else if (a[j] == L'\\' && j + 1 == a.size()) cmdline += L"\\\\";
            else cmdline += a[j];
        }
        cmdline += L'"';
    }
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdBuf(cmdline.begin(), cmdline.end());
    cmdBuf.push_back(L'\0');
    BOOL ok = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(wr);
    if (!ok) { CloseHandle(rd); return -1; }
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(rd, buf, sizeof(buf), &got, nullptr) && got > 0) feed(buf, got);
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    flush();
    return (int)code;
#else
    int fds[2];
    if (pipe(fds) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) { close(fds[0]); close(fds[1]); return -1; }
    if (pid == 0) {
        dup2(fds[1], STDOUT_FILENO);
        dup2(fds[1], STDERR_FILENO);
        close(fds[0]);
        close(fds[1]);
        std::vector<char*> cargv;
        for (auto& a : argv) cargv.push_back(const_cast<char*>(a.c_str()));
        cargv.push_back(nullptr);
        execvp(cargv[0], cargv.data());
        _exit(127);
    }
    close(fds[1]);
    char buf[4096];
    ssize_t got;
    while ((got = read(fds[0], buf, sizeof(buf))) > 0) feed(buf, (size_t)got);
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    flush();
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return -1;
#endif
}

// ------------------------------------------------------------------- status
struct Status {
    std::string file;  // status file path (UTF-8)
    void write(const std::string& state, int progress, const std::string& message,
               const std::string& extra = "") const {
        if (file.empty()) return;
        std::string body = "state=" + state + "\nprogress=" + std::to_string(progress) +
                           "\nmessage=" + message + "\n" + extra;
        std::string tmp = file + ".tmp";
        {
            std::ofstream o(u8path(tmp), std::ios::binary | std::ios::trunc);
            if (!o) return;
            o << body;
        }
#ifdef _WIN32
        MoveFileExW(utf8ToWide(tmp).c_str(), utf8ToWide(file).c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
        std::error_code ec;
        fs::rename(u8path(tmp), u8path(file), ec);
        if (ec) {  // fallback: direct write
            std::ofstream o(u8path(file), std::ios::binary | std::ios::trunc);
            o << body;
            fs::remove(u8path(tmp), ec);
        }
#endif
    }
    void error(const std::string& message) const { write("error", 0, message); }
};

// ------------------------------------------------------------- URL / title
static bool isYouTubeUrl(const std::string& url) {
    std::string u = trim(url);
    std::string low = toLower(u);
    size_t scheme = low.find("://");
    if (scheme == std::string::npos) return false;
    std::string rest = low.substr(scheme + 3);
    size_t slash = rest.find_first_of("/?#");
    std::string host = rest.substr(0, slash);
    size_t at = host.rfind('@');
    if (at != std::string::npos) host = host.substr(at + 1);
    size_t colon = host.find(':');
    if (colon != std::string::npos) host = host.substr(0, colon);
    static const char* ok[] = {"youtube.com", "www.youtube.com", "m.youtube.com",
                               "music.youtube.com", "youtu.be", "www.youtu.be",
                               "youtube-nocookie.com", "www.youtube-nocookie.com"};
    for (const char* h : ok) if (host == h) return true;
    return false;
}

static std::string sanitizeTitle(std::string t) {
    std::string out;
    for (size_t i = 0; i < t.size(); i++) {
        unsigned char c = (unsigned char)t[i];
        if (c < 0x20 || c == 0x7F) continue;
        if (std::string("<>:\"/\\|?*").find((char)c) != std::string::npos) {
            out += ' ';
            continue;
        }
        out += (char)c;
    }
    // Collapse whitespace runs.
    std::string collapsed;
    bool lastSpace = true;
    for (char c : out) {
        if (c == ' ' || c == '\t') {
            if (!lastSpace) collapsed += ' ';
            lastSpace = true;
        } else {
            collapsed += c;
            lastSpace = false;
        }
    }
    collapsed = trim(collapsed);
    while (!collapsed.empty() && (collapsed.back() == '.' || collapsed.back() == ' '))
        collapsed.pop_back();
    // Trim to ~90 bytes without splitting a UTF-8 sequence.
    if (collapsed.size() > 90) {
        size_t cut = 90;
        while (cut > 0 && ((unsigned char)collapsed[cut] & 0xC0) == 0x80) cut--;
        collapsed = trim(collapsed.substr(0, cut));
        while (!collapsed.empty() && collapsed.back() == '.') collapsed.pop_back();
    }
    if (collapsed.empty()) collapsed = "audio";
    return collapsed;
}

// Title may carry explicit BPM / key ("122 BPM", "G minor", "F#min") — those
// beat local analysis when present.
static int bpmFromTitle(const std::string& title) {
    static const std::regex re(R"((\d{2,3})\s*bpm)", std::regex::icase);
    std::smatch m;
    if (std::regex_search(title, m, re)) {
        int v = std::stoi(m[1].str());
        if (v >= 40 && v <= 260) return v;
    }
    return 0;
}
static std::string keyFromTitle(const std::string& title) {
    auto norm = [](std::string root, const std::string& mode) -> std::string {
        if (!root.empty()) root[0] = (char)std::toupper((unsigned char)root[0]);
        bool minor = (mode == "min" || mode == "minor" || mode == "m");
        return root + (minor ? "min" : "maj");
    };
    std::smatch m;
    static const std::regex re1(R"(\b([A-Ga-g])(#|b)?\s*(minor|major|min|maj)\b)",
                                std::regex::icase);
    if (std::regex_search(title, m, re1))
        return norm(m[1].str() + m[2].str(), toLower(m[3].str()));
    static const std::regex re2(R"(\b([A-Ga-g])(#|b)m\b)");
    if (std::regex_search(title, m, re2))
        return norm(m[1].str() + m[2].str(), "m");
    static const std::regex re3(R"(\b([A-Ga-g])m\b)");
    if (std::regex_search(title, m, re3)) return norm(m[1].str(), "m");
    return "";
}

// Optional extra yt-dlp args from env (space-separated), e.g. a proxy or
// --no-check-certificates behind a TLS-intercepting network. Unset normally.
static std::vector<std::string> ytdlpExtraArgs() {
    std::vector<std::string> out;
    const char* v = std::getenv("DK_SECRET_LINK_YTDLP_ARGS");
    if (!v) return out;
    std::string cur;
    for (const char* p = v;; p++) {
        if (*p == ' ' || *p == '\t' || *p == '\0') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
            if (*p == '\0') break;
        } else cur += *p;
    }
    return out;
}
static std::vector<std::string> ytdlpCmd(const std::string& ytdlp,
                                         std::vector<std::string> args) {
    std::vector<std::string> cmd{ytdlp};
    for (auto& a : ytdlpExtraArgs()) cmd.push_back(a);
    for (auto& a : args) cmd.push_back(a);
    return cmd;
}

// While a grab runs, drop a lock file beside the exe so a concurrent
// `update` (spawned when the plugin opens) never swaps yt-dlp mid-download.
struct GrabLock {
    fs::path path;
    GrabLock() {
        std::error_code ec;
        path = exeDir() / ".grab-active";
        std::ofstream o(path, std::ios::binary | std::ios::trunc);
        o << (long long)std::time(nullptr) << "\n";
    }
    ~GrabLock() { std::error_code ec; fs::remove(path, ec); }
};
static bool grabInProgress() {
    std::error_code ec;
    fs::path lock = exeDir() / ".grab-active";
    if (!fs::exists(lock, ec)) return false;
    auto mtime = fs::last_write_time(lock, ec);
    if (ec) return false;
    auto age = std::chrono::duration_cast<std::chrono::minutes>(
        fs::file_time_type::clock::now() - mtime);
    return age.count() < 15;  // stale lock from a crashed grab: ignore
}

// --------------------------------------------------------------------- grab
static int cmdGrab(const std::string& url, const std::string& outdirStr,
                   const std::string& statusFile) {
    Status st{statusFile};
    GrabLock grabLock;
    std::error_code ec;
    fs::path outdir = u8path(outdirStr);
    fs::create_directories(outdir, ec);
    fs::path tmpDir = outdir / ".tmp";
    fs::create_directories(tmpDir, ec);

    auto cleanupTmp = [&](const std::string& tag) {
        std::error_code e;
        for (auto& entry : fs::directory_iterator(tmpDir, e)) {
            if (pathStr(entry.path().filename()).rfind(tag, 0) == 0)
                fs::remove(entry.path(), e);
        }
    };
    std::string tag = "dk" + std::to_string(
#ifdef _WIN32
        (long long)GetCurrentProcessId()
#else
        (long long)getpid()
#endif
    );

    if (!isYouTubeUrl(url)) {
        st.error("Link inválido: cole um link público do YouTube.");
        return 2;
    }
    std::string ytdlp = findTool("yt-dlp");
    std::string ffmpeg = findTool("ffmpeg");
    // macOS without a bundled ffmpeg: /usr/bin/afconvert (ships with
    // macOS) converts m4a/AAC to WAV but not opus/webm, so ask yt-dlp
    // for m4a audio instead. With ffmpeg beside the exe (Windows, and
    // Mac if ever bundled) behavior is unchanged: opus + ffmpeg.
    bool useAfconvert = false;
#ifdef __APPLE__
    if (toolBesideExe("ffmpeg").empty()) {
        std::error_code afEc;
        useAfconvert = fs::exists(u8path("/usr/bin/afconvert"), afEc);
    }
#endif
    const std::string formatSelector =
        useAfconvert
            ? "bestaudio[ext=m4a]/bestaudio[acodec^=mp4a]/best[ext=mp4]"
            : "bestaudio[abr<=192]/bestaudio/best";

    // One yt-dlp call for title + download: extraction (webpage + player
    // API) costs seconds, and the old two-call flow paid it twice.
    // --print with --no-simulate prints the title, then downloads.
    st.write("downloading", 2, "Baixando o áudio...");
    std::string title;
    std::string lastErr;
    std::string outTemplate = pathStr(tmpDir / u8path(tag + ".%(ext)s"));
    static const std::regex pctRe(R"(\[download\]\s+(\d+(?:\.\d+)?)%)");
    int code = 1;
    // YouTube occasionally 403s a format URL; one retry gets fresh URLs.
    for (int attempt = 0; attempt < 2; attempt++) {
        if (attempt > 0) {
            cleanupTmp(tag);
            st.write("downloading", 3, "Tentando de novo...");
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        int lastPct = -1;
        code = runCmd(ytdlpCmd(ytdlp, {"--no-playlist", "--no-warnings", "--newline",
                       "--no-part", "--force-overwrites", "--no-simulate",
                       "--print", "%(title)s",
                       "--concurrent-fragments", "8",
                       "--http-chunk-size", "10M",
                       "--socket-timeout", "15",
                       "--retries", "3", "--fragment-retries", "3",
                       "--extractor-retries", "2",
                       "-f", formatSelector,
                       "-o", outTemplate, url}),
                      [&](const std::string& line) {
                          std::smatch m;
                          if (std::regex_search(line, m, pctRe)) {
                              double pct = std::stod(m[1].str());
                              int mapped = 3 + (int)(pct * 0.67);  // 3..70
                              if (mapped != lastPct) {
                                  lastPct = mapped;
                                  st.write("downloading", mapped, "Baixando o áudio...");
                              }
                          } else if (line.rfind("ERROR", 0) == 0) {
                              lastErr = line;
                          } else if (title.empty() && line.rfind("[download]", 0) != 0) {
                              title = trim(line);
                          }
                      });
        if (code == 0) break;
    }
    fs::path downloaded;
    for (auto& entry : fs::directory_iterator(tmpDir, ec)) {
        std::string name = pathStr(entry.path().filename());
        if (name.rfind(tag + ".", 0) == 0 && entry.is_regular_file(ec) &&
            entry.file_size(ec) > 0) {
            downloaded = entry.path();
            break;
        }
    }
    if (code != 0 || downloaded.empty()) {
        std::fprintf(stderr, "yt-dlp download failed (%d): %s\n", code, lastErr.c_str());
        cleanupTmp(tag);
        st.error(title.empty()
                     ? "Não consegui acessar esse vídeo. Confira se o link é público."
                     : "Falha no download. O vídeo pode ser privado ou estar bloqueado.");
        return 4;
    }
    if (title.empty()) title = "audio";

    st.write("converting", 75, "Convertendo para WAV...");
    fs::path wavTmp = tmpDir / u8path(tag + ".converted.wav");
    fs::remove(wavTmp, ec);  // afconvert refuses to overwrite an existing file
    if (useAfconvert) {
        // WAVE container, little-endian signed 16-bit PCM at 44.1 kHz,
        // forced stereo — the same output shape as the ffmpeg path.
        code = runCmd({"/usr/bin/afconvert", "-f", "WAVE", "-d", "LEI16@44100",
                       "-c", "2", pathStr(downloaded), pathStr(wavTmp)},
                      [](const std::string&) {});
    } else {
        code = runCmd({ffmpeg, "-nostdin", "-y", "-v", "error", "-threads", "0",
                       "-i", pathStr(downloaded),
                       "-map", "0:a:0", "-vn", "-ar", "44100", "-ac", "2",
                       "-sample_fmt", "s16", pathStr(wavTmp)},
                      [](const std::string&) {});
    }
    if (code != 0 || !fs::exists(wavTmp, ec)) {
        cleanupTmp(tag);
        st.error("Falha ao converter o áudio para WAV.");
        return 5;
    }
    fs::remove(downloaded, ec);

    st.write("analyzing", 85, "Analisando BPM e tom...");
    dka::Wav wav;
    int bpm = bpmFromTitle(title);
    std::string key = keyFromTitle(title);
    if (dka::loadWav(pathStr(wavTmp), wav)) {
        // BPM and key are independent: run them side by side when both needed.
        std::thread keyThread;
        std::string keyEst;
        if (key.empty())
            keyThread = std::thread([&]() { keyEst = dka::estimateKey(wav); });
        if (bpm == 0) {
            double est = dka::estimateBpm(wav);
            if (est > 0) bpm = (int)std::lround(est);
        }
        if (keyThread.joinable()) { keyThread.join(); key = keyEst; }
    }
    if (bpm == 0) bpm = 120;         // last-resort defaults, never block the grab
    if (key.empty()) key = "Cmin";

    // Drop BPM/key tokens already in the title — they are in the suffix.
    std::string nameTitle = title;
    nameTitle = std::regex_replace(nameTitle,
                                   std::regex(R"(\b\d{2,3}\s*bpm\b)", std::regex::icase), " ");
    nameTitle = std::regex_replace(
        nameTitle,
        std::regex(R"(\b[A-Ga-g](#|b)?\s*(minor|major|min|maj)\b)", std::regex::icase), " ");
    std::string baseName = "愛 " + sanitizeTitle(nameTitle) + " - " + std::to_string(bpm) +
                           "BPM - " + key;
    fs::path finalPath = outdir / u8path(baseName + ".wav");
    for (int i = 2; fs::exists(finalPath, ec); i++)
        finalPath = outdir / u8path(baseName + " (" + std::to_string(i) + ").wav");

    fs::rename(wavTmp, finalPath, ec);
    if (ec) {  // cross-device etc.: copy then remove
        ec.clear();
        fs::copy_file(wavTmp, finalPath, fs::copy_options::overwrite_existing, ec);
        fs::remove(wavTmp, ec);
        if (!fs::exists(finalPath, ec)) {
            cleanupTmp(tag);
            st.error("Não consegui salvar o arquivo na pasta de destino.");
            return 6;
        }
    }
    cleanupTmp(tag);
    std::string absFinal = pathStr(fs::absolute(finalPath, ec));
    st.write("done", 100, "Pronto! É só arrastar pro FL.",
             "file=" + absFinal + "\nbpm=" + std::to_string(bpm) + "\nkey=" + key + "\n");
    std::printf("file=%s\nbpm=%d\nkey=%s\n", absFinal.c_str(), bpm, key.c_str());
    return 0;
}

// ------------------------------------------------------------------- update
static void logLine(const fs::path& logPath, const std::string& msg) {
    std::ofstream o(logPath, std::ios::binary | std::ios::app);
    if (!o) return;
    std::time_t now = std::time(nullptr);
    char ts[32];
    std::strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    o << "[" << ts << "] " << msg << "\n";
}

static int cmdUpdate(bool force) {
    // Never break the plugin: always exit 0.
    try {
        fs::path dir = exeDir();
        if (grabInProgress()) {
            // Never swap yt-dlp under a running download; try next open.
            logLine(dir / "update.log", "update adiado (download em andamento)");
            return 0;
        }
        fs::path stamp = dir / ".last-update";
        fs::path logPath = dir / "update.log";
        std::error_code ec;
        if (!force && fs::exists(stamp, ec)) {
            std::ifstream in(stamp);
            long long last = 0;
            in >> last;
            long long now = (long long)std::time(nullptr);
            if (last > 0 && now - last < 24 * 3600) {
                logLine(logPath, "update ignorado (throttle 24h)");
                return 0;
            }
        }
        std::string ytdlp = findTool("yt-dlp");
        fs::path ytdlpPath = u8path(ytdlp);
        bool beside = fs::exists(ytdlpPath, ec) && ytdlpPath.has_parent_path();
        fs::path backup;
        if (beside) {
            backup = ytdlpPath;
            backup += ".bak";
            fs::copy_file(ytdlpPath, backup, fs::copy_options::overwrite_existing, ec);
            ec.clear();
        }
        std::string tail;
        int code = runCmd(ytdlpCmd(ytdlp, {"-U"}), [&](const std::string& line) {
            tail = line;
            logLine(logPath, "yt-dlp -U: " + line);
        });
        if (code != 0 && beside && fs::exists(backup, ec)) {
            fs::copy_file(backup, ytdlpPath, fs::copy_options::overwrite_existing, ec);
            logLine(logPath, "update falhou (codigo " + std::to_string(code) +
                                 "), backup restaurado");
        } else {
            logLine(logPath, "update ok: " + tail);
        }
        std::ofstream out(stamp, std::ios::trunc);
        out << (long long)std::time(nullptr) << "\n";
    } catch (...) {
        // swallow: update must never crash the caller
    }
    return 0;
}

// ------------------------------------------------------------------ analyze
static int cmdAnalyze(const std::string& wavPath) {
    dka::Wav wav;
    if (!dka::loadWav(wavPath, wav)) {
        std::fprintf(stderr, "não consegui ler o WAV: %s\n", wavPath.c_str());
        return 1;
    }
    double bpm = dka::estimateBpm(wav);
    std::string key = dka::estimateKey(wav);
    std::printf("bpm=%d key=%s\n", bpm > 0 ? (int)std::lround(bpm) : 0, key.c_str());
    return 0;
}

static int runMain(const std::vector<std::string>& args) {
    if (args.size() >= 2 && args[1] == "grab" && args.size() == 5)
        return cmdGrab(args[2], args[3], args[4]);
    if (args.size() >= 2 && args[1] == "update")
        return cmdUpdate(args.size() >= 3 && args[2] == "--force");
    if (args.size() >= 3 && args[1] == "analyze")
        return cmdAnalyze(args[2]);
    std::fprintf(stderr,
                 "uso:\n"
                 "  dksecretlink-engine grab \"<youtube-url>\" \"<outdir>\" \"<statusfile>\"\n"
                 "  dksecretlink-engine update [--force]\n"
                 "  dksecretlink-engine analyze \"<wav>\"\n");
    return 64;
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    std::vector<std::string> args;
    for (int i = 0; i < argc; i++) args.push_back(wideToUtf8(argv[i]));
    return runMain(args);
}
#else
int main(int argc, char** argv) {
    return runMain(std::vector<std::string>(argv, argv + argc));
}
#endif
