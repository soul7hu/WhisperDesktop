// Opt-in benchmark for Patch 64's transcript serializer scratch-buffer reuse.
// Legacy formatter mirrors the pre-Patch64 TranscriptSerializer writer.
#include "TranscriptSerializer.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace allocation_counter {
thread_local bool enabled = false;
thread_local std::size_t calls = 0;
thread_local std::size_t bytes = 0;
void record(std::size_t n) noexcept { if (enabled) { ++calls; bytes += n; } }
}
void* operator new(std::size_t n) {
    if (n == 0) n = 1;
    if (void* p = std::malloc(n)) { allocation_counter::record(n); return p; }
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace legacy {
using namespace WhisperDesktop::TranscriptSerializer;
void padded(std::string& out, std::uint64_t value, std::size_t width) {
    const std::string digits = std::to_string(value);
    if (digits.size() < width) out.append(width - digits.size(), '0');
    out.append(digits);
}
std::string timestamp(std::uint64_t ticks, char separator) {
    constexpr std::uint64_t perSecond = 10'000'000ull;
    constexpr std::uint64_t perMs = 10'000ull;
    const auto seconds = ticks / perSecond;
    const auto hours = seconds / 3600;
    const auto minutes = (seconds / 60) % 60;
    const auto secs = seconds % 60;
    const auto ms = (ticks % perSecond) / perMs;
    std::string out;
    out.reserve(32);
    padded(out, hours, 2); out.push_back(':');
    padded(out, minutes, 2); out.push_back(':');
    padded(out, secs, 2); out.push_back(separator);
    padded(out, ms, 3);
    return out;
}
std::string_view trim(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    return s;
}
template<class Sink>
bool write(const CueView* cues, std::size_t count, Format format, Sink&& sink) {
    if (format != Format::Text && format != Format::TextTimestamps &&
        format != Format::SubRip && format != Format::WebVtt) return false;
    static constexpr char bom[] = {char(0xEF), char(0xBB), char(0xBF)};
    if (!sink(std::string_view(bom, sizeof(bom)))) return false;
    if (format == Format::WebVtt && !sink(std::string_view("WEBVTT\r\n\r\n"))) return false;
    for (std::size_t i = 0; i < count; ++i) {
        const CueView cue = cues[i];
        const std::string_view text = trim(cue.text);
        std::string line;
        switch (format) {
        case Format::Text:
            if (!text.empty()) line.append(text.data(), text.size());
            line += "\r\n"; break;
        case Format::TextTimestamps:
            line = "["; line += timestamp(cue.begin, '.'); line += " --> ";
            line += timestamp(cue.end, '.'); line += "]  ";
            if (!text.empty()) line.append(text.data(), text.size());
            line += "\r\n"; break;
        case Format::SubRip:
            line = std::to_string(i + 1); line += "\r\n";
            line += timestamp(cue.begin, ','); line += " --> ";
            line += timestamp(cue.end, ','); line += "\r\n";
            if (!text.empty()) line.append(text.data(), text.size());
            line += "\r\n\r\n"; break;
        case Format::WebVtt:
            line = timestamp(cue.begin, '.'); line += " --> ";
            line += timestamp(cue.end, '.'); line += "\r\n";
            if (!text.empty()) line.append(text.data(), text.size());
            line += "\r\n\r\n"; break;
        default: return false;
        }
        if (!sink(std::string_view(line))) return false;
    }
    return true;
}
}

namespace bench {
using namespace WhisperDesktop::TranscriptSerializer;
struct Digest {
    std::uint64_t hash = 14695981039346656037ull;
    std::uint64_t bytes = 0;
    void add(std::string_view s) noexcept {
        for (unsigned char c : s) { hash ^= c; hash *= 1099511628211ull; }
        bytes += s.size();
    }
};
template<class Writer>
bool toString(Writer&& writer, const std::vector<CueView>& cues, Format fmt, std::string& out) {
    out.clear();
    auto sink = [&out](std::string_view s) { out.append(s.data(), s.size()); return true; };
    return writer(cues.data(), cues.size(), fmt, sink);
}
template<class Writer>
Digest digest(Writer&& writer, const std::vector<CueView>& cues, Format fmt, std::size_t reps) {
    Digest d;
    auto sink = [&d](std::string_view s) noexcept { d.add(s); return true; };
    for (std::size_t i = 0; i < reps; ++i)
        if (!writer(cues.data(), cues.size(), fmt, sink)) return {};
    return d;
}
struct Sample { double ms = 0; Digest digest; };
template<class Writer>
Sample timed(Writer&& writer, const std::vector<CueView>& cues, Format fmt, std::size_t reps) {
    Digest d;
    auto sink = [&d](std::string_view s) noexcept { d.add(s); return true; };
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < reps; ++i)
        if (!writer(cues.data(), cues.size(), fmt, sink)) return {};
    const auto stop = std::chrono::steady_clock::now();
    return {std::chrono::duration<double, std::milli>(stop - start).count(), d};
}
template<class Writer>
std::pair<std::size_t,std::size_t> allocations(Writer&& writer, const std::vector<CueView>& cues, Format fmt) {
    allocation_counter::calls = allocation_counter::bytes = 0;
    allocation_counter::enabled = true;
    Digest d;
    auto sink = [&d](std::string_view s) noexcept { d.add(s); return true; };
    const bool ok = writer(cues.data(), cues.size(), fmt, sink);
    allocation_counter::enabled = false;
    if (!ok) return {0,0};
    return {allocation_counter::calls, allocation_counter::bytes};
}
double median(std::array<double,31> values, std::size_t n) {
    std::sort(values.begin(), values.begin()+n);
    return values[n/2];
}
std::size_t parse(const char* s, std::size_t max, std::size_t& out) {
    if (!s || !*s || *s=='-') return 0;
    char* end=nullptr; const auto v=std::strtoull(s,&end,10);
    if (end==s || *end!='\0' || v==0 || v>max) return 0;
    out=static_cast<std::size_t>(v); return 1;
}
const char* name(Format f) {
    switch(f) { case Format::Text:return "Text"; case Format::TextTimestamps:return "TextTimestamps";
    case Format::SubRip:return "SubRip"; case Format::WebVtt:return "WebVTT"; default:return "?"; }
}
int run(int argc, char** argv) {
    std::size_t count=50000, reps=3, samples=7;
    if ((argc>1 && !parse(argv[1],2000000,count)) ||
        (argc>2 && !parse(argv[2],100,reps)) ||
        (argc>3 && !parse(argv[3],31,samples)) || argc>4 || samples<3 || samples%2==0) {
        std::fprintf(stderr,"Usage: SerializerBenchmark [cue-count<=2000000] [repetitions<=100] [odd-samples 3..31]\n");
        return 2;
    }
    static const char* text[] = {
        " A clear English sentence with a few words.",
        "\tA leading tab should be removed before serialization.",
        "اردیبهشت، متن فارسی با نشانه‌گذاری؛ و نیم‌فاصله.",
        "Mixed English and فارسی with Unicode punctuation — keep every byte.",
        "", "A repeated refrain can be genuine; do not remove it.",
        "Numbers 1234567890, symbols !? and a longer cue for buffer growth."
    };
    std::vector<std::string> owned; owned.reserve(count);
    for (std::size_t i=0;i<count;++i) owned.emplace_back(text[i % (sizeof(text)/sizeof(text[0]))]);
    std::vector<CueView> cues; cues.reserve(count);
    constexpr std::uint64_t perSecond=10'000'000ull, perHour=3600ull*perSecond;
    for (std::size_t i=0;i<count;++i) {
        const auto begin=(std::uint64_t(i)*7919ull)%(130ull*perHour);
        const auto duration=(2ull+std::uint64_t(i%45))*perSecond;
        cues.push_back({begin,begin+duration,owned[i]});
    }
    auto current=[](const CueView* p,std::size_t n,Format f,auto&& sink) {
        return WhisperDesktop::TranscriptSerializer::write(p,n,f,std::forward<decltype(sink)>(sink));
    };
    auto before=[](const CueView* p,std::size_t n,Format f,auto&& sink) {
        return legacy::write(p,n,f,std::forward<decltype(sink)>(sink));
    };
    const std::array<Format,4> formats={Format::Text,Format::TextTimestamps,Format::SubRip,Format::WebVtt};
    std::printf("WhisperDesktop serializer benchmark (Patch 65)\nCues: %zu | repetitions/sample: %zu | samples: %zu | warmups: 1\n",count,reps,samples);
    std::printf("Sink: allocation-free byte count + FNV-1a hash; input prepared before timing.\n");
    std::printf("Allocation metrics count ordinary global C++ new/new[] only; aligned/C allocator calls are not counted.\n\n");
    for (Format f:formats) {
        std::string oldBytes,newBytes;
        if (!toString(before,cues,f,oldBytes) || !toString(current,cues,f,newBytes) || oldBytes!=newBytes) {
            std::fprintf(stderr,"%s output differs byte-for-byte; timing refused.\n",name(f)); return 3;
        }
        const Digest expected=digest(before,cues,f,1), actual=digest(current,cues,f,1);
        if (expected.hash!=actual.hash || expected.bytes!=actual.bytes || expected.bytes!=oldBytes.size()) {
            std::fprintf(stderr,"%s digest parity failed; timing refused.\n",name(f)); return 4;
        }
        (void)digest(before,cues,f,reps); (void)digest(current,cues,f,reps);
        std::array<Sample,31> oldSamples{},newSamples{};
        for (std::size_t i=0;i<samples;++i) {
            if (i%2==0) { oldSamples[i]=timed(before,cues,f,reps); newSamples[i]=timed(current,cues,f,reps); }
            else { newSamples[i]=timed(current,cues,f,reps); oldSamples[i]=timed(before,cues,f,reps); }
            if (oldSamples[i].digest.hash!=newSamples[i].digest.hash || oldSamples[i].digest.bytes!=newSamples[i].digest.bytes) return 5;
        }
        const auto oldAlloc=allocations(before,cues,f),newAlloc=allocations(current,cues,f);
        std::array<double,31> oldTimes{},newTimes{}; double oldLo=oldSamples[0].ms,oldHi=oldLo,newLo=newSamples[0].ms,newHi=newLo;
        for (std::size_t i=0;i<samples;++i) { oldTimes[i]=oldSamples[i].ms; newTimes[i]=newSamples[i].ms;
            oldLo=std::min(oldLo,oldTimes[i]); oldHi=std::max(oldHi,oldTimes[i]);
            newLo=std::min(newLo,newTimes[i]); newHi=std::max(newHi,newTimes[i]); }
        const double oldMedian=median(oldTimes,samples),newMedian=median(newTimes,samples);
        const double bytesPerRun=double(expected.bytes)*reps;
        std::printf("%s | identical bytes: %zu | hash: %016llx\n",name(f),oldBytes.size(),(unsigned long long)expected.hash);
        std::printf("  pre-P64: median %.3f ms, spread %.3f ms, %0.f cues/s, %.0f bytes/s, %zu global-new allocs, %zu bytes/serialization\n",
            oldMedian,oldHi-oldLo,(double(count)*reps)/(oldMedian/1000.0),bytesPerRun/(oldMedian/1000.0),oldAlloc.first,oldAlloc.second);
        std::printf("  Patch64: median %.3f ms, spread %.3f ms, %0.f cues/s, %.0f bytes/s, %zu global-new allocs, %zu bytes/serialization\n",
            newMedian,newHi-newLo,(double(count)*reps)/(newMedian/1000.0),bytesPerRun/(newMedian/1000.0),newAlloc.first,newAlloc.second);
        std::printf("  median time ratio (pre-P64 / Patch64): %.3fx\n\n",newMedian>0?oldMedian/newMedian:0.0);
    }
    std::puts("No performance threshold is applied. Compare runs on the same machine/build settings.");
    return 0;
}
}
int main(int argc,char** argv) { return bench::run(argc,argv); }
