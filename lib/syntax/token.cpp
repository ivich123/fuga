
#include "fuga/syntax/token.hpp"

namespace fuga {

std::string_view to_string(TokenKind kind) {
    switch (kind) {
        case TokenKind::KwKey:
            return "KwKey";
        case TokenKind::KwTime:
            return "KwTime";
        case TokenKind::KwTempo:
            return "KwTempo";
        case TokenKind::KwStyle:
            return "KwStyle";
        case TokenKind::KwVoice:
            return "KwVoice";
        case TokenKind::KwMajor:
            return "KwMajor";
        case TokenKind::KwMinor:
            return "KwMinor";
        case TokenKind::KwPickup:
            return "KwPickup";
        case TokenKind::KwPhrase:
            return "KwPhrase";
        case TokenKind::KwChords:
            return "KwChords";
        case TokenKind::KwProgression:
            return "KwProgression";
        case TokenKind::KwPattern:
            return "KwPattern";
        case TokenKind::KwUse:
            return "KwUse";
        case TokenKind::Chord:
            return "Chord";
        case TokenKind::Identifier:
            return "Identifier";
        case TokenKind::PitchClass:
            return "PitchClass";
        case TokenKind::Note:
            return "Note";
        case TokenKind::Rest:
            return "Rest";
        case TokenKind::Duration:
            return "Duration";
        case TokenKind::Cell:
            return "Cell";
        case TokenKind::Dynamic:
            return "Dynamic";
        case TokenKind::Integer:
            return "Integer";
        case TokenKind::String:
            return "String";
        case TokenKind::Slash:
            return "Slash";
        case TokenKind::LBrace:
            return "LBrace";
        case TokenKind::RBrace:
            return "RBrace";
        case TokenKind::Bar:
            return "Bar";
        case TokenKind::Tie:
            return "Tie";
        case TokenKind::Star:
            return "Star";
        case TokenKind::LParen:
            return "LParen";
        case TokenKind::RParen:
            return "RParen";
        case TokenKind::Eof:
            return "Eof";
        case TokenKind::Error:
            return "Error";
    }
    return "?";
}

}  // namespace fuga