// DK Secret Link 愛 — local BPM + key analysis (no external deps).
// Tempo: spectral-flux onset envelope -> autocorrelation with harmonic
// scoring, folded into the trap-friendly 90-180 BPM range.
// Key: FFT chroma -> Krumhansl-Schmuckler major/minor profiles.
#pragma once
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace dka {

inline bool debugOn() {
    const char* v = std::getenv("DK_DEBUG");
    return v && v[0] && v[0] != '0';
}

// ---------- WAV loading (PCM 16/24/32, float32; mono mixdown) ----------
// Chunk-walking parser: unknown chunks (fact, LIST, bext, ...) are skipped
// and fmt sizes 16/18/40 (incl. WAVE_FORMAT_EXTENSIBLE) are accepted, so
// WAVs from ffmpeg and from macOS afconvert both load.
struct Wav {
    int sampleRate = 0;
    std::vector<double> mono;  // normalized [-1,1]
};

inline uint16_t rd16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
inline uint32_t rd32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

inline bool loadWav(const std::string& path, Wav& out) {
#ifdef _WIN32
    // path is UTF-8; fopen would mangle non-ASCII (愛 etc.) on Windows.
    int wn = MultiByteToWideChar(CP_UTF8, 0, path.data(), (int)path.size(), nullptr, 0);
    std::wstring wpath((size_t)wn, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.data(), (int)path.size(), wpath.data(), wn);
    FILE* f = _wfopen(wpath.c_str(), L"rb");
#else
    FILE* f = std::fopen(path.c_str(), "rb");
#endif
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 44) { std::fclose(f); return false; }
    std::vector<uint8_t> buf((size_t)sz);
    if (std::fread(buf.data(), 1, buf.size(), f) != buf.size()) { std::fclose(f); return false; }
    std::fclose(f);
    if (std::memcmp(buf.data(), "RIFF", 4) != 0 || std::memcmp(buf.data() + 8, "WAVE", 4) != 0)
        return false;
    int fmt = 0, channels = 0, bits = 0, sr = 0;
    const uint8_t* data = nullptr;
    size_t dataLen = 0;
    size_t pos = 12;
    while (pos + 8 <= buf.size()) {
        const uint8_t* hdr = buf.data() + pos;
        uint32_t chunkLen = rd32(hdr + 4);
        const uint8_t* body = hdr + 8;
        if (pos + 8 + chunkLen > buf.size()) chunkLen = (uint32_t)(buf.size() - pos - 8);
        if (std::memcmp(hdr, "fmt ", 4) == 0 && chunkLen >= 16) {
            fmt = rd16(body);
            channels = rd16(body + 2);
            sr = (int)rd32(body + 4);
            bits = rd16(body + 14);
            if (fmt == 0xFFFE && chunkLen >= 26) fmt = rd16(body + 24);  // extensible subformat
        } else if (std::memcmp(hdr, "data", 4) == 0) {
            data = body;
            dataLen = chunkLen;
        }
        pos += 8 + chunkLen + (chunkLen & 1);
    }
    if (!data || channels < 1 || sr < 4000 || bits < 8) return false;
    int bytesPer = bits / 8;
    size_t frames = dataLen / (size_t)(bytesPer * channels);
    out.sampleRate = sr;
    out.mono.assign(frames, 0.0);
    for (size_t i = 0; i < frames; i++) {
        double sum = 0;
        for (int c = 0; c < channels; c++) {
            const uint8_t* p = data + (i * channels + c) * bytesPer;
            double v = 0;
            if (fmt == 3 && bits == 32) {
                float fv; std::memcpy(&fv, p, 4); v = fv;
            } else if (bits == 16) {
                v = (int16_t)rd16(p) / 32768.0;
            } else if (bits == 24) {
                int32_t iv = (int32_t)(p[0] | (p[1] << 8) | (p[2] << 16));
                if (iv & 0x800000) iv -= 0x1000000;
                v = iv / 8388608.0;
            } else if (bits == 32) {
                v = (int32_t)rd32(p) / 2147483648.0;
            } else if (bits == 8) {
                v = (p[0] - 128) / 128.0;
            }
            sum += v;
        }
        out.mono[i] = sum / channels;
    }
    return frames > (size_t)sr;  // at least ~1s
}

// ---------- FFT (iterative radix-2) ----------
inline void fft(std::vector<std::complex<double>>& a) {
    size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double ang = -2 * M_PI / (double)len;
        std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1, 0);
            for (size_t j = 0; j < len / 2; j++) {
                std::complex<double> u = a[i + j];
                std::complex<double> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

// Magnitude spectrum of one Hann-windowed frame starting at `start`.
// Window + FFT buffer are cached per size (thread_local: BPM and key run
// in parallel threads) instead of allocating and recomputing cos() for
// every one of the thousands of frames.
inline void frameMag(const std::vector<double>& x, size_t start, size_t n,
                     std::vector<double>& mag) {
    thread_local std::vector<std::complex<double>> buf;
    thread_local std::vector<double> win;
    thread_local size_t winN = 0;
    if (winN != n) {
        win.assign(n, 0.0);
        for (size_t i = 0; i < n; i++)
            win[i] = 0.5 - 0.5 * std::cos(2 * M_PI * (double)i / (double)(n - 1));
        winN = n;
    }
    buf.assign(n, std::complex<double>(0, 0));
    for (size_t i = 0; i < n; i++) {
        double s = (start + i < x.size()) ? x[start + i] : 0.0;
        buf[i] = s * win[i];
    }
    fft(buf);
    mag.assign(n / 2, 0.0);
    for (size_t i = 0; i < n / 2; i++) mag[i] = std::abs(buf[i]) / (double)n;
}

// Bounded analysis window: whole file up to ~90s; longer tracks analyze a
// 75s slice starting 10s in (skips intro/tag, plenty for tempo + key).
// Keeps analysis time flat no matter how long the video is.
inline void analysisWindow(const Wav& w, size_t& begin, size_t& end) {
    begin = 0;
    end = w.mono.size();
    const size_t sr = (size_t)std::max(w.sampleRate, 1);
    if (end > sr * 90) {
        begin = sr * 10;
        end = std::min(w.mono.size(), begin + sr * 75);
    }
}

// ---------- BPM ----------
inline double estimateBpm(const Wav& w) {
    const size_t N = 2048, HOP = 512;
    double fps = (double)w.sampleRate / (double)HOP;
    size_t winBegin = 0, winEnd = 0;
    analysisWindow(w, winBegin, winEnd);
    std::vector<double> prev, mag;
    std::vector<double> env;
    env.reserve((winEnd - winBegin) / HOP);
    for (size_t start = winBegin; start + N <= winEnd; start += HOP) {
        frameMag(w.mono, start, N, mag);
        double flux = 0;
        if (!prev.empty()) {
            for (size_t i = 1; i < mag.size(); i++) {
                double d = std::log1p(mag[i] * 100.0) - std::log1p(prev[i] * 100.0);
                if (d > 0) flux += d;
            }
        }
        env.push_back(flux);
        prev = mag;
    }
    if (env.size() < 200) return 0;
    // Trim leading closeBy-silence.
    double mx = *std::max_element(env.begin(), env.end());
    size_t first = 0;
    while (first + 100 < env.size() && env[first] < 0.05 * mx) first++;
    if (first > 0) env.erase(env.begin(), env.begin() + (long)first);
    // Light smoothing (3-tap) then mean removal.
    std::vector<double> sm(env.size());
    for (size_t i = 0; i < env.size(); i++) {
        double a = env[i > 0 ? i - 1 : i], b = env[i], c = env[i + 1 < env.size() ? i + 1 : i];
        sm[i] = (a + 2 * b + c) / 4.0;
    }
    double mean = 0;
    for (double v : sm) mean += v;
    mean /= (double)sm.size();
    for (double& v : sm) v -= mean;

    int maxLag = (int)std::ceil(fps * 60.0 / 35.0);
    maxLag = std::min(maxLag, (int)sm.size() / 2);
    std::vector<double> r(maxLag + 2, 0.0);
    double r0 = 0;
    for (double v : sm) r0 += v * v;
    if (r0 <= 0) return 0;
    for (int lag = 0; lag <= maxLag; lag++) {
        double s = 0;
        size_t n = sm.size() - (size_t)lag;
        for (size_t i = 0; i < n; i++) s += sm[i] * sm[i + lag];
        r[lag] = s / (double)n / (r0 / (double)sm.size());
    }
    auto rat = [&](double lag) -> double {
        if (lag < 1 || lag > maxLag) return 0.0;
        int i = (int)std::floor(lag);
        double frac = lag - i;
        return r[i] * (1 - frac) + r[std::min(i + 1, maxLag)] * frac;
    };
    // Score each candidate tempo: autocorrelation at its lag plus harmonics
    // (2 beats, 4 beats, half beat), mild log-prior centred on 125 BPM.
    struct Cand { double bpm, score; };
    std::vector<Cand> cands;
    for (double bpm = 55.0; bpm <= 210.0; bpm += 0.25) {
        double lag = fps * 60.0 / bpm;
        double score = rat(lag) + 0.55 * rat(2 * lag) + 0.30 * rat(4 * lag) + 0.35 * rat(lag / 2);
        double prior = std::exp(-0.5 * std::pow(std::log2(bpm / 125.0) / 1.1, 2));
        cands.push_back({bpm, score * (0.55 + 0.45 * prior)});
    }
    std::sort(cands.begin(), cands.end(),
              [](const Cand& a, const Cand& b) { return a.score > b.score; });
    if (debugOn()) {
        std::fprintf(stderr, "[bpm] top candidates:");
        int shown = 0;
        std::vector<double> picked;
        for (auto& c : cands) {
            bool closeBy = false;
            for (double p : picked) if (std::fabs(p - c.bpm) < 4) closeBy = true;
            if (closeBy) continue;
            picked.push_back(c.bpm);
            std::fprintf(stderr, " %.1f(%.3f)", c.bpm, c.score);
            if (++shown >= 8) break;
        }
        std::fprintf(stderr, "\n");
    }
    double bpm = cands[0].bpm;
    // Parabolic refinement around the peak using raw score curve.
    auto scoreAt = [&](double b) {
        double lag = fps * 60.0 / b;
        return rat(lag) + 0.55 * rat(2 * lag) + 0.30 * rat(4 * lag) + 0.35 * rat(lag / 2);
    };
    double s0 = scoreAt(bpm - 0.25), s1 = scoreAt(bpm), s2 = scoreAt(bpm + 0.25);
    double denom = (s0 - 2 * s1 + s2);
    if (std::fabs(denom) > 1e-12) {
        double shift = 0.5 * (s0 - s2) / denom;
        if (std::fabs(shift) <= 1.0) bpm += shift * 0.25;
    }
    // Trap half/double fold into ~90-180.
    while (bpm < 90.0) bpm *= 2.0;
    while (bpm > 180.0) bpm /= 2.0;
    return bpm;
}

// ---------- Key ----------
inline const char* noteName(int pc) {
    static const char* names[12] = {"C", "C#", "D", "Eb", "E", "F",
                                    "F#", "G", "Ab", "A", "Bb", "B"};
    return names[((pc % 12) + 12) % 12];
}

inline std::string estimateKey(const Wav& w) {
    const size_t N = 8192, HOP = 4096;
    size_t winBegin = 0, winEnd = 0;
    analysisWindow(w, winBegin, winEnd);
    // Bin -> pitch-class/weight table, built once per (N, sampleRate)
    // instead of log2+exp per bin per frame.
    struct BinInfo { int pc; double wgt; };
    thread_local std::vector<BinInfo> binTable;
    thread_local size_t binTableN = 0;
    thread_local int binTableSr = 0;
    if (binTableN != N || binTableSr != w.sampleRate) {
        binTable.assign(N / 2, {-1, 0.0});
        for (size_t i = 2; i < N / 2; i++) {
            double freq = (double)i * w.sampleRate / (double)N;
            if (freq < 45.0 || freq > 5000.0) continue;
            double midi = 69.0 + 12.0 * std::log2(freq / 440.0);
            long nearest = std::lround(midi);
            int pc = (int)((nearest % 12 + 12) % 12);
            double dev = std::fabs(midi - (double)nearest);
            binTable[i] = {pc, std::exp(-0.5 * std::pow(dev / 0.35, 2))};
        }
        binTableN = N;
        binTableSr = w.sampleRate;
    }
    // Two chromas blended: magnitude (melody/harmony) + energy (mag^2, where
    // the 808/bass root dominates — decisive in trap). Tuned on E85
    // (122 BPM, Gmin): magnitude-only said Amin, blend says Gmin clearly.
    double chromaMag[12] = {0}, chromaEnergy[12] = {0};
    std::vector<double> mag;
    for (size_t start = winBegin; start + N <= winEnd; start += HOP) {
        frameMag(w.mono, start, N, mag);
        double frameEnergy = 0;
        for (double m : mag) frameEnergy += m;
        if (frameEnergy < 1e-6) continue;
        for (size_t i = 2; i < mag.size(); i++) {
            const BinInfo& b = binTable[i];
            if (b.pc < 0) continue;
            chromaMag[b.pc] += mag[i] * b.wgt;
            chromaEnergy[b.pc] += mag[i] * mag[i] * b.wgt;
        }
    }
    double totMag = 0, totEnergy = 0;
    for (int i = 0; i < 12; i++) { totMag += chromaMag[i]; totEnergy += chromaEnergy[i]; }
    if (totMag <= 0 || totEnergy <= 0) return "";
    double chroma[12];
    double total = 0;
    for (int i = 0; i < 12; i++) {
        chroma[i] = chromaMag[i] / totMag + chromaEnergy[i] / totEnergy;
        total += chroma[i];
    }
    for (double& c : chroma) c /= total;
    if (debugOn()) {
        std::fprintf(stderr, "[key] chroma:");
        for (int i = 0; i < 12; i++) std::fprintf(stderr, " %s=%.3f", noteName(i), chroma[i]);
        std::fprintf(stderr, "\n");
    }
    // Krumhansl-Schmuckler profiles.
    static const double majorP[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09,
                                      2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
    static const double minorP[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53,
                                      2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
    struct KC { int root; bool minor; double corr; };
    std::vector<KC> results;
    for (int root = 0; root < 12; root++) {
        for (int mode = 0; mode < 2; mode++) {
            const double* prof = mode ? minorP : majorP;
            double mc = 0, mp = 0;
            for (int i = 0; i < 12; i++) { mc += chroma[i]; mp += prof[i]; }
            mc /= 12; mp /= 12;
            double num = 0, dc = 0, dp = 0;
            for (int i = 0; i < 12; i++) {
                double c = chroma[(root + i) % 12] - mc;
                double p = prof[i] - mp;
                num += c * p; dc += c * c; dp += p * p;
            }
            double corr = num / std::sqrt(dc * dp + 1e-18);
            results.push_back({root, mode == 1, corr});
        }
    }
    std::sort(results.begin(), results.end(),
              [](const KC& a, const KC& b) { return a.corr > b.corr; });
    if (debugOn()) {
        std::fprintf(stderr, "[key] top:");
        for (int i = 0; i < 6 && i < (int)results.size(); i++)
            std::fprintf(stderr, " %s%s(%.3f)", noteName(results[i].root),
                         results[i].minor ? "min" : "maj", results[i].corr);
        std::fprintf(stderr, "\n");
    }
    const KC& best = results[0];
    return std::string(noteName(best.root)) + (best.minor ? "min" : "maj");
}

}  // namespace dka
