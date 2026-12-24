/// @file expand.cpp
/// @brief Implementation of the expansion phase.

#include "fuga/syntax/expand.hpp"

#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "fuga/syntax/key.hpp"

namespace fuga {

namespace {

/// @brief Gives what is written before @p call, its dynamics and tempos, to @p first, the
///        first note, rest or chord it plays, which keeps any of its own.
template <typename E>
void give_marks(const ast::Call& call, E& first) {
    if (!first.dynamic) first.dynamic = call.dynamic;
    if (!first.change) first.change = call.change;
    if (!first.tempo) first.tempo = call.tempo;
    if (!first.tempo_change) first.tempo_change = call.tempo_change;
}

/// @brief Expands the declarations of one kind: phrases (with Bar) or
///        progressions (with ChordBar).
template <typename Decl, typename BarT>
class Expander {
public:
    /// @param kind `phrase` or `progression`: for the messages and the rule ids.
    Expander(std::vector<Decl>& declared, std::string kind, const ast::KeySig& key,
             DiagnosticEngine& diags)
        : declared_(declared), kind_(std::move(kind)), key_(key), diags_(diags) {
        for (std::size_t i = 0; i < declared_.size(); ++i) index_[declared_[i].name] = i;
        state_.assign(declared_.size(), State::Waiting);
    }

    /// @brief Names that only a voice on drums plays, and what each one is: `a drum
    ///        pattern`. They are not expanded here, and calling one is reported.
    void set_drums(std::map<std::string, std::string> drums) { drums_ = std::move(drums); }

    /// @brief Expands every declaration, used or not.
    void expand_all() {
        for (const Decl& decl : declared_) {
            if (!drums_.contains(decl.name)) bars_of({decl.name, 0, decl.loc, {}, {}, {}, {}});
        }
    }

    /// @brief The bars of @p parts, with every call replaced.
    /// @param owner How to call them in a message, e.g. `voice 'bass'`.
    std::vector<BarT> expand(const std::vector<ast::Part<BarT>>& parts, const std::string& owner) {
        std::vector<BarT> out;
        for (const ast::Part<BarT>& part : parts) {
            if (const BarT* bar = std::get_if<BarT>(&part)) {
                out.push_back(*bar);
            } else {
                add_call(std::get<ast::Call>(part), out);
            }
            if (out.size() > kMaxBars) {
                diags_.error(location_of(part),
                             owner + " would have more than " + std::to_string(kMaxBars) +
                                 " bars once its calls are expanded",
                             "too-many-bars");
                out.resize(kMaxBars);
                break;
            }
        }
        return out;
    }

private:
    /// @brief Where each declaration is while it is being expanded.
    enum class State { Waiting, InProgress, Done };

    /// @brief Where a part starts, for the messages.
    static SourceLoc location_of(const ast::Part<BarT>& part) {
        if (const BarT* bar = std::get_if<BarT>(&part)) return bar->loc;
        return std::get<ast::Call>(part).loc;
    }

    /// @brief The bars of the declaration called, expanded the first time.
    /// @return nullptr if it does not exist or calls itself (already reported).
    const std::vector<BarT>* bars_of(const ast::Call& call) {
        if (const auto drum = drums_.find(call.name); drum != drums_.end()) {
            diags_.error(call.loc,
                         "'" + call.name + "' is " + drum->second +
                             ": only a voice on drums plays it, as in `voice beat on drums { " +
                             call.name + " }`",
                         "unknown-" + kind_);
            return nullptr;
        }
        const auto found = index_.find(call.name);
        if (found == index_.end()) {
            diags_.error(call.loc, "unknown " + kind_ + " '" + call.name + "'", "unknown-" + kind_);
            return nullptr;
        }
        const std::size_t i = found->second;
        if (state_[i] == State::InProgress) {
            report_cycle(call);
            return nullptr;
        }
        if (state_[i] == State::Waiting) {
            state_[i] = State::InProgress;
            stack_.push_back(call.name);
            Decl& decl = declared_[i];
            decl.bars = expand(decl.parts, kind_ + " '" + decl.name + "'");
            stack_.pop_back();
            state_[i] = State::Done;
        }
        return &declared_[i].bars;
    }

    /// @brief Reports a cycle, with the calls that make it: `a -> b -> a`.
    void report_cycle(const ast::Call& call) {
        std::string path;
        bool in_cycle = false;
        for (const std::string& name : stack_) {
            in_cycle = in_cycle || name == call.name;
            if (in_cycle) path += name + " -> ";
        }
        diags_.error(call.loc, kind_ + " '" + call.name + "' calls itself: " + path + call.name,
                     "recursive-" + kind_);
    }

    /// @brief Adds a copy of the bars of a call to @p out, moved if it says so.
    void add_call(const ast::Call& call, std::vector<BarT>& out) {
        const std::vector<BarT>* bars = bars_of(call);
        if (!bars) return;
        for (std::size_t i = 0; i < bars->size() && out.size() <= kMaxBars; ++i) {
            BarT bar = (*bars)[i];  // a copy: the declaration may be called again
            // `@f chorus`: the dynamic or tempo written before the call starts it, unless
            // its own first note has one.
            if (i == 0 && !bar.events.empty()) give_marks(call, bar.events.front());
            if constexpr (std::is_same_v<BarT, ast::Bar>) {
                if (bar.phrase.empty()) {  // not empty if it comes from an inner phrase
                    bar.phrase = call.name;
                    bar.phrase_bar = i + 1;
                }
                for (ast::Event& ev : bar.events) {
                    if (ev.kind != ast::EventKind::Note || call.steps == 0) continue;
                    if (!ev.written) ev.written = ev.pitch;  // an inner call may have moved it
                    if (!transpose(ev.pitch, call.steps, key_)) {
                        diags_.error(call.loc,
                                     "phrase '" + call.name +
                                         "' cannot be moved that far (a note would leave the "
                                         "octaves 0 to 9, or need three sharps or flats)");
                    }
                }
            } else {
                if (bar.progression.empty()) {
                    bar.progression = call.name;
                    bar.progression_bar = i + 1;
                }
            }
            out.push_back(std::move(bar));
        }
    }

    std::vector<Decl>& declared_;               ///< Where the expanded bars are stored.
    std::string kind_;                          ///< `phrase` or `progression`.
    const ast::KeySig& key_;                    ///< To move phrases along the scale.
    DiagnosticEngine& diags_;                   ///< Where mistakes are reported.
    std::map<std::string, std::size_t> index_;  ///< Name to position in declared_.
    std::vector<State> state_;                  ///< One per declaration.
    std::map<std::string, std::string> drums_;  ///< Names only a voice on drums plays.
    std::vector<std::string> stack_;            ///< Declarations being expanded now.
};

/// @brief A bar of rests that lasts a whole bar of @p time: one rest per beat.
ast::Bar rest_bar(const ast::TimeSig& time, SourceLoc loc) {
    ast::Bar bar;
    bar.loc = loc;
    ast::Event rest;
    rest.kind = ast::EventKind::Rest;
    rest.value.denominator = time.beat_unit;
    rest.loc = loc;
    bar.events.assign(time.beats, rest);
    return bar;
}

/// @brief What a voice on drums plays, or a part of it: bars, and the hits in them.
struct Drums {
    std::vector<ast::Bar> bars;      ///< Rests as long as each bar, for the length checks.
    std::vector<ast::DrumHit> hits;  ///< Their `bar` counts from the first of these bars.

    /// @brief Adds @p more after these bars.
    void append(const Drums& more) {
        const std::size_t offset = bars.size();
        bars.insert(bars.end(), more.bars.begin(), more.bars.end());
        for (ast::DrumHit hit : more.hits) {
            hit.bar += offset;
            hits.push_back(std::move(hit));
        }
    }
};

/// @brief Expands what voices on drums call: patterns, phrases made of patterns, and phrases
///        of rests. Each one is expanded once and reused, and a phrase that calls itself is
///        reported, as Expander does for notes.
class DrumExpander {
public:
    /// @param drum_phrases The phrases that call patterns, or other such phrases.
    DrumExpander(const ast::Score& score, const std::set<std::string>& drum_phrases,
                 DiagnosticEngine& diags)
        : score_(score), drum_phrases_(drum_phrases), diags_(diags) {}

    /// @brief Expands every phrase of drums, used or not, so its mistakes are found.
    void expand_all() {
        for (const ast::Phrase& phrase : score_.phrases) {
            if (drum_phrases_.contains(phrase.name))
                of({phrase.name, 0, phrase.loc, {}, {}, {}, {}});
        }
    }

    /// @brief What @p parts play: their bars of rest and the drums they call.
    /// @param owner How to call them in a message, e.g. `voice 'beat'`.
    Drums expand(const std::vector<ast::Part<ast::Bar>>& parts, const std::string& owner) {
        Drums out;
        for (const ast::Part<ast::Bar>& part : parts) {
            SourceLoc loc;
            if (const auto* bar = std::get_if<ast::Bar>(&part)) {
                loc = bar->loc;
                if (rests_only(*bar)) out.bars.push_back(*bar);
            } else {
                const auto& call = std::get<ast::Call>(part);
                loc = call.loc;
                if (const Drums* called = of(call)) {
                    // Its bars are where it is called: a pattern does not fit in a pickup
                    // because of the call, not because of how it is written.
                    const std::size_t first = out.bars.size();
                    out.append(*called);
                    for (std::size_t b = first; b < out.bars.size(); ++b) out.bars[b].loc = loc;
                    // `@p groove`: its first bar carries the dynamic or tempo, unless it has
                    // its own.
                    if (first < out.bars.size() && !out.bars[first].events.empty()) {
                        give_marks(call, out.bars[first].events.front());
                    }
                }
            }
            if (out.bars.size() > kMaxBars) {
                diags_.error(loc,
                             owner + " would have more than " + std::to_string(kMaxBars) +
                                 " bars once its calls are expanded",
                             "too-many-bars");
                out.bars.resize(kMaxBars);
                break;
            }
        }
        return out;
    }

private:
    enum class State { InProgress, Done };

    /// @brief True if @p bar has only rests, as a voice on drums needs; reported if not.
    bool rests_only(const ast::Bar& bar) {
        for (const ast::Event& ev : bar.events) {
            if (ev.kind == ast::EventKind::Note) {
                diags_.error(ev.loc, "a voice on drums plays patterns, not notes");
                return false;
            }
        }
        return true;
    }

    /// @brief What a call plays, expanded the first time.
    /// @return nullptr after a mistake, already reported.
    const Drums* of(const ast::Call& call) {
        if (call.steps != 0) {
            diags_.error(call.loc, "drums cannot be moved up or down");
            return nullptr;
        }
        if (const auto done = done_.find(call.name); done != done_.end()) return &done->second;

        const ast::Phrase* phrase = ast::find_by_name(score_.phrases, call.name);
        if (!phrase || !drum_phrases_.contains(phrase->name)) {
            if (const ast::Pattern* pattern = ast::find_by_name(score_.patterns, call.name)) {
                return &(done_[call.name] = of_pattern(*pattern));
            }
        }
        if (!phrase) {
            diags_.error(call.loc, "unknown pattern '" + call.name + "'", "unknown-pattern");
            return nullptr;
        }
        if (!drum_phrases_.contains(phrase->name)) {
            // A phrase of notes, already expanded: only its rests can be played on drums.
            Drums rests;
            for (const ast::Bar& bar : phrase->bars) {
                if (!rests_only(bar)) return nullptr;
                rests.bars.push_back(bar);
            }
            return &(done_[call.name] = std::move(rests));
        }

        if (const auto state = state_.find(phrase->name); state != state_.end()) {
            // In progress: Done would have been found above.
            std::string path;
            bool in_cycle = false;
            for (const std::string& name : stack_) {
                in_cycle = in_cycle || name == call.name;
                if (in_cycle) path += name + " -> ";
            }
            diags_.error(call.loc, "phrase '" + call.name + "' calls itself: " + path + call.name,
                         "recursive-phrase");
            return nullptr;
        }
        state_[phrase->name] = State::InProgress;
        stack_.push_back(phrase->name);
        Drums drums = expand(phrase->parts, "phrase '" + phrase->name + "'");
        stack_.pop_back();
        state_[phrase->name] = State::Done;
        return &(done_[call.name] = std::move(drums));
    }

    /// @brief The bars and hits of a pattern.
    [[nodiscard]] Drums of_pattern(const ast::Pattern& pattern) const {
        Drums out;
        for (std::size_t b = 0; b < pattern.rows.front().bars.size(); ++b) {
            out.bars.push_back(rest_bar(score_.time, pattern.loc));
            for (const ast::DrumRow& row : pattern.rows) {
                const std::vector<ast::Hit>& cells = row.bars[b];
                for (std::size_t c = 0; c < cells.size(); ++c) {
                    if (cells[c] != ast::Hit::Rest) {
                        out.hits.push_back({b, c, cells.size(), row.drum, cells[c], row.loc});
                    }
                }
            }
        }
        return out;
    }

    const ast::Score& score_;
    const std::set<std::string>& drum_phrases_;
    DiagnosticEngine& diags_;
    std::map<std::string, Drums> done_;   ///< Calls already expanded.
    std::map<std::string, State> state_;  ///< Phrases of drums being expanded, or done.
    std::vector<std::string> stack_;      ///< Phrases of drums being expanded now.
};

/// @brief The phrases that only a voice on drums plays: those that call a pattern, or
///        another such phrase.
std::set<std::string> drum_phrases_of(const ast::Score& score) {
    std::set<std::string> drums;
    for (bool grew = true; grew;) {
        grew = false;
        for (const ast::Phrase& phrase : score.phrases) {
            if (drums.contains(phrase.name)) continue;
            for (const ast::Part<ast::Bar>& part : phrase.parts) {
                const auto* call = std::get_if<ast::Call>(&part);
                if (!call) continue;
                const bool pattern = !ast::find_by_name(score.phrases, call->name) &&
                                     ast::find_by_name(score.patterns, call->name);
                if (pattern || drums.contains(call->name)) {
                    drums.insert(phrase.name);
                    grew = true;
                    break;
                }
            }
        }
    }
    return drums;
}

}  // namespace

void expand(ast::Score& score, DiagnosticEngine& diags) {
    // What only a voice on drums plays: patterns, and the phrases that call them.
    const std::set<std::string> drum_phrases = drum_phrases_of(score);
    std::map<std::string, std::string> drums;
    for (const ast::Pattern& pattern : score.patterns) {
        if (!ast::find_by_name(score.phrases, pattern.name)) drums[pattern.name] = "a drum pattern";
    }
    for (const std::string& name : drum_phrases) drums[name] = "a phrase of drums";

    Expander<ast::Phrase, ast::Bar> phrases(score.phrases, "phrase", score.key, diags);
    phrases.set_drums(drums);
    phrases.expand_all();
    for (ast::Voice& voice : score.voices) {
        if (!voice.is_drums())
            voice.bars = phrases.expand(voice.parts, "voice '" + voice.name + "'");
    }

    DrumExpander drum_expander(score, drum_phrases, diags);
    drum_expander.expand_all();
    for (ast::Voice& voice : score.voices) {
        if (!voice.is_drums()) continue;
        Drums played = drum_expander.expand(voice.parts, "voice '" + voice.name + "'");
        voice.bars = std::move(played.bars);
        voice.hits = std::move(played.hits);
    }

    Expander<ast::Progression, ast::ChordBar> progressions(score.progressions, "progression",
                                                           score.key, diags);
    progressions.expand_all();
    if (score.chords) score.chords->bars = progressions.expand(score.chords->parts, "'chords'");
}

}  // namespace fuga
