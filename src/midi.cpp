#include "midi.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>
#include <utility>

namespace ch {
namespace {
using Bytes = std::string;
using View = std::string_view;
using Tick = std::uint64_t;
constexpr std::size_t max_bytes = 64ULL * 1024 * 1024;
constexpr std::size_t max_events = 1'000'000;
constexpr std::uint32_t max_vlq = 0x0fffffff;
struct Unsupported : std::runtime_error {
    using std::runtime_error::runtime_error;
};
[[noreturn]] void reject(const char* reason) { throw Unsupported(reason); }
unsigned byte(char c) { return static_cast<unsigned char>(c); }
class Reader {
    View data_;
    std::size_t pos_ = 0;
public:
    explicit Reader(View data) : data_(data) {}
    bool done() const { return pos_ == data_.size(); }
    std::size_t position() const { return pos_; }
    unsigned peek() const {
        if (done()) reject("Truncated MIDI data");
        return byte(data_[pos_]);
    }
    unsigned get() { unsigned v = peek(); ++pos_; return v; }
    View take(std::size_t count) {
        if (count > data_.size() - pos_) reject("Truncated MIDI chunk or event");
        auto result = data_.substr(pos_, count);
        pos_ += count;
        return result;
    }
    std::uint32_t be(unsigned n) {
        std::uint32_t v = 0;
        while (n--) v = (v << 8) | get();
        return v;
    }
    std::uint32_t vlq() {
        std::uint32_t v = 0;
        for (unsigned i = 0; i < 4; ++i) {
            const auto b = get();
            v = (v << 7) | (b & 127);
            if (!(b & 128)) return v;
        }
        reject("Invalid MIDI variable-length quantity");
    }
};
void append_be32(Bytes& out, std::size_t value) {
    if (value > std::numeric_limits<std::uint32_t>::max())
        reject("MIDI track exceeds 32-bit length");
    auto n = static_cast<std::uint32_t>(value);
    for (int shift : {24, 16, 8, 0}) out += static_cast<char>((n >> shift) & 255);
}
void append_vlq(Bytes& out, Tick value) {
    if (value > max_vlq) reject("MIDI delta exceeds VLQ limit");
    std::array<char, 4> buf{};
    std::size_t i = buf.size() - 1;
    buf[i] = static_cast<char>(value & 127);
    while ((value >>= 7) != 0) buf[--i] = static_cast<char>((value & 127) | 128);
    out.append(buf.data() + i, buf.size() - i);
}
struct Event {
    Tick tick;
    Bytes message;  // Full status byte, including when originally running status.
    bool operator==(const Event&) const = default;
};
struct Track {
    View raw; // Entire MTrk chunk, including header.
    Bytes name;
    std::vector<Event> events;
};
bool meta(const Event& e, unsigned type) {
    return e.message.size() >= 2 && byte(e.message[0]) == 255 && byte(e.message[1]) == type;
}
bool note_message(const Event& e) {
    auto k = byte(e.message[0]) >> 4;
    return k == 8 || k == 9;
}
bool phrase_message(const Event& e) {
    return note_message(e) && (byte(e.message[1]) == 105 || byte(e.message[1]) == 106);
}
bool has_phrase(const Track& tr) {
    return std::any_of(tr.events.begin(), tr.events.end(), phrase_message);
}
View meta_payload(const Event& e) {
    Reader r(e.message);
    r.get();
    r.get();
    auto result = r.take(r.vlq());
    if (!r.done()) reject("Invalid MIDI meta event length");
    return result;
}
Track parse_track(View chunk, std::size_t& event_budget) {
    Reader r(chunk.substr(8));
    Track tr{chunk, {}, {}};
    Tick tick = 0;
    unsigned running = 0;
    bool named = false;
    while (!r.done()) {
        if (!event_budget) reject("MIDI event limit exceeded");
        --event_budget;
        const auto delta = r.vlq();
        if (tick > std::numeric_limits<Tick>::max() - delta) reject("MIDI tick overflow");
        tick += delta;
        const auto start = r.position();
        unsigned status;
        if (r.peek() >= 128) status = r.get();
        else {
            if (!running) reject("Invalid MIDI running status");
            status = running;
        }
        Bytes msg;
        if (status == 255 || status == 240 || status == 247) {
            if (status == 255) r.get();
            r.take(r.vlq());
            msg = Bytes(chunk.substr(8 + start, r.position() - start));
            running = 0;
        } else if (status >= 128 && status < 240) {
            running = status;
            const unsigned kind = status >> 4;
            msg += static_cast<char>(status);
            const auto m = r.take(kind == 12 || kind == 13 ? 1 : 2);
            for (auto c : m) if (byte(c) >= 128) reject("Invalid MIDI channel data");
            msg.append(m);
        } else reject("Unsupported MIDI status");
        Event event{tick, std::move(msg)};
        if (meta(event, 3)) {
            if (named) reject("Ambiguous MIDI track name");
            named = true;
            tr.name = Bytes(meta_payload(event));
        }
        if (meta(event, 47)) {
            if (!meta_payload(event).empty() || !r.done()) reject("Invalid end-of-track event");
        }
        tr.events.push_back(std::move(event));
    }
    if (tr.events.empty() || !meta(tr.events.back(),47))
        reject("Missing MIDI end-of-track event");
    return tr;
}
struct Span {
    Tick start;
    Tick end;
    Bytes on;
    Bytes off;
    bool operator==(const Span&) const = default;
};
enum class PitchSet { phrase105, pitched };
bool selected(PitchSet set, unsigned pitch) {
    return set == PitchSet::phrase105 ? pitch == 105 : pitch >= 36 && pitch <= 84;
}
std::vector<Span> spans(const Track& tr, PitchSet set) {
    std::array<std::optional<Event>, 16 * 128> active{};
    std::vector<Span> result;
    for (const auto& e : tr.events) {
        if (!note_message(e)) continue;
        auto status = byte(e.message[0]), pitch = byte(e.message[1]);
        if (!selected(set, pitch)) continue;
        auto& slot = active[(status & 15) * 128 + pitch];
        if ((status >> 4) == 9 && byte(e.message[2])) {
            if (slot) reject("Overlapping equal-pitch MIDI notes");
            slot = e;
        } else {
            if (!slot) reject("Unmatched MIDI note-off");
            if (slot->tick >= e.tick) reject("Zero-length MIDI note");
            result.push_back({slot->tick, e.tick, slot->message, e.message});
            slot.reset();
        }
    }
    for (auto& slot : active) if (slot) reject("Unterminated MIDI note");
    std::sort(result.begin(), result.end(), [](const Span& a, const Span& b) {
        return a.start < b.start || (a.start == b.start && a.end < b.end);
    });
    return result;
}
void check_harmony_notes(const Track& tr) {
    for (const auto& e : tr.events) if (note_message(e)) {
        const auto p = byte(e.message[1]);
        if (!selected(PitchSet::pitched,p) && p != 116)
            reject("Unsupported harmony note or marker; leaving chart unchanged");
    }
}
std::optional<std::size_t> covering(const std::vector<Span>& phrases, const Span& note) {
    auto it = std::upper_bound(phrases.begin(), phrases.end(), note.start,
        [](Tick start,const Span& p){return start < p.start;});
    if (it == phrases.begin()) return {};
    --it;
    if (it->start <= note.start && note.end <= it->end)
        return static_cast<std::size_t>(it - phrases.begin());
    return {};
}
Bytes rewrite_harm2(const Track& tr, const std::vector<Span>& chosen) {
    // The original events stay in relative order. Insert phrase end before
    // phrase start at shared tick boundaries, and keep a leading name at tick 0.
    struct Ordered { Event event; int priority; };
    std::vector<Ordered> ordered;
    ordered.reserve(tr.events.size() + 2 * chosen.size());
    for (std::size_t i = 0; i + 1 < tr.events.size(); ++i) {
        const auto& e = tr.events[i];
        ordered.push_back({e, (i == 0 && e.tick == 0 && meta(e,3)) ? 0 : 3});
    }
    for (const auto& p : chosen) {
        ordered.push_back({{p.start,p.on},2});
        ordered.push_back({{p.end,p.off},1});
    }
    auto end = tr.events.back();
    end.tick = std::max(end.tick, chosen.back().end);
    ordered.push_back({end,4});
    std::stable_sort(ordered.begin(), ordered.end(), [](const Ordered& a, const Ordered& b) {
        return a.event.tick < b.event.tick ||
               (a.event.tick == b.event.tick && a.priority < b.priority);
    });
    Bytes stream;
    Tick previous = 0;
    for (const auto& item : ordered) {
        const auto& e = item.event;
        append_vlq(stream, e.tick - previous);
        stream += e.message;
        if (stream.size() > max_bytes) reject("Repaired MIDI exceeds size limit");
        previous = e.tick;
    }
    Bytes chunk = "MTrk";
    append_be32(chunk,stream.size());
    chunk += stream;

    // Re-parse the result; no non-phrase event may change (except EOT).
    std::size_t budget = max_events;
    auto parsed = parse_track(chunk,budget);
    if (parsed.events.back() != end || spans(parsed,PitchSet::phrase105) != chosen)
        reject("Repaired MIDI phrase verification failed");
    std::size_t orig = 0;
    for (std::size_t i = 0; i + 1 < parsed.events.size(); ++i) {
        const auto& e = parsed.events[i];
        if (phrase_message(e)) continue;
        if (orig + 1 >= tr.events.size() || e != tr.events[orig++])
            reject("Non-phrase event changed during MIDI repair");
    }
    if (orig + 1 != tr.events.size()) reject("Non-phrase MIDI event lost");
    return chunk;
}
Harm2Repair unchanged(const char* reason) {
    return {Harm2Status::unchanged,0,0,0,reason,{}};
}
Harm2Repair repair_impl(View input) {
    if (input.size() > max_bytes) reject("MIDI exceeds repair size limit");
    Reader r(input);
    if (r.take(4) != "MThd" || r.be(4) != 6) reject("Unsupported MIDI header");
    auto fmt = r.be(2), count = r.be(2), division = r.be(2);
    if (fmt != 1 || !division || (division & 0x8000))
        reject("Only SMF type 1 with PPQN timing is supported");
    if (!count || count > 1024) reject("MIDI track count outside repair limits");
    std::vector<View> raw_tracks;
    std::optional<Track> h1,h2,h3;
    std::size_t h2_index = 0, budget = max_events;
    for (std::size_t i=0;i<count;++i) {
        const auto start = r.position();
        if (r.take(4) != "MTrk") reject("Expected MIDI track chunk");
        const auto n = r.be(4);
        r.take(n);
        const auto raw = input.substr(start,r.position()-start);
        raw_tracks.push_back(raw);
        auto tr = parse_track(raw,budget);
        auto select = [&](std::optional<Track>& dest) {
            if (dest) reject("Duplicate harmony track");
            dest = std::move(tr);
        };
        if (tr.name == "HARM1") select(h1);
        else if (tr.name == "HARM2") {select(h2);h2_index=i;}
        else if (tr.name == "HARM3") select(h3);
    }
    if (!r.done()) reject("Unexpected trailing MIDI data");
    if (!h2) return unchanged("HARM2 absent");
    if (has_phrase(*h2)) return unchanged("HARM2 already has phrase markers");
    check_harmony_notes(*h2);
    auto notes2 = spans(*h2,PitchSet::pitched);
    if (notes2.empty()) return unchanged("HARM2 has no pitched notes");
    if (!h1) reject("HARM1 donor track absent");
    for (const auto& e : h1->events)
        if (phrase_message(e) && byte(e.message[1]) == 106)
            reject("HARM1 contains note-106 markers; manual review required");
    auto phrases = spans(*h1,PitchSet::phrase105);
    if (phrases.empty()) reject("HARM1 has no note-105 phrases");
    for (std::size_t i=1;i<phrases.size();++i)
        if (phrases[i-1].end > phrases[i].start) reject("Overlapping HARM1 phrases");

    std::vector<bool> used(phrases.size(),false);
    for (const auto& n : notes2) {
        auto p = covering(phrases,n);
        if (!p) reject("HARM2 note lies outside HARM1 phrases");
        used[*p] = true;
    }
    std::vector<Span> chosen;
    for (std::size_t i=0;i<phrases.size();++i) if (used[i]) chosen.push_back(phrases[i]);
    std::size_t h3_count=0;
    if (h3) {
        // Avoid guessing how to merge independent HARM3 phrase layouts.
        if (has_phrase(*h3)) reject("HARM3 has independent phrase markers; manual review required");
        check_harmony_notes(*h3);
        auto notes3 = spans(*h3,PitchSet::pitched);
        h3_count = notes3.size();
        for (const auto& n : notes3)
            if (!covering(chosen,n)) reject("HARM3 note not covered by proposed HARM2 phrases");
    }
    auto replacement = rewrite_harm2(*h2,chosen);
    Bytes output(input.substr(0,14));
    for (std::size_t i=0;i<raw_tracks.size();++i) {
        output.append(i == h2_index ? View(replacement) : raw_tracks[i]);
        if (output.size() > max_bytes) reject("Repaired MIDI exceeds size limit");
    }
    return {Harm2Status::repaired,chosen.size(),notes2.size(),h3_count,
            "Added HARM2 note-105 phrases",std::move(output)};
}
}
Harm2Repair repair_harm2_phrases(std::string_view midi) {
    try { return repair_impl(midi); }
    catch (const Unsupported& e) {
        return {Harm2Status::skipped,0,0,0,e.what(),{}};
    }
}
}
