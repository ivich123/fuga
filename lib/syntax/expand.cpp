/// @file expand.cpp
/// @brief Implementation of the expansion phase.

#include "fuga/syntax/expand.hpp"

#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "fuga/syntax/key.hpp"

namespace fuga {

namespace {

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

    /// @brief Expands every declaration, used or not.
    void expand_all() {
        for (const Decl& decl : declared_) bars_of({decl.name, 0, decl.loc});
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
    std::vector<std::string> stack_;            ///< Declarations being expanded now.
};

}  // namespace

void expand(ast::Score& score, DiagnosticEngine& diags) {
    Expander<ast::Phrase, ast::Bar> phrases(score.phrases, "phrase", score.key, diags);
    phrases.expand_all();
    for (ast::Voice& voice : score.voices) {
        voice.bars = phrases.expand(voice.parts, "voice '" + voice.name + "'");
    }

    Expander<ast::Progression, ast::ChordBar> progressions(score.progressions, "progression",
                                                           score.key, diags);
    progressions.expand_all();
    if (score.chords) score.chords->bars = progressions.expand(score.chords->parts, "'chords'");
}

}  // namespace fuga
