// Automaton.h - deterministic finite automata and the automaton store.
//
// Course link: Chapter 2, p.69 "Deterministic Finite Automaton (DFA)" defines a
// DFA as the 5-tuple (E, Sigma, delta, e0, F): a set of states, an input alphabet,
// a transition function E x Sigma -> E, an initial state and a set of final
// states, and notes that "each entry in the transition table is a single state".
// The Automaton struct below stores exactly those five components:
//   E      -> states
//   Sigma  -> the 256 byte values (each transition carries the set of bytes it reads)
//   delta  -> transitions (validated so that no state has two transitions on one byte)
//   e0     -> start
//   F      -> states whose `accepting` flag is true
// Accepting states additionally carry the token class they recognise ("NFA with
// actions on final states", Chapter 2, p.53).
//
// Project brief 4.1: automata are stored in an array of structures and can be
// inserted, deleted and searched by unique ID (AutomatonStore).
#pragma once

#include <bitset>
#include <string>
#include <vector>

#include "Token.h"

namespace minipy {

using CharSet = std::bitset<256>;

// Helpers for building character sets.
CharSet charsOf(const std::string& chars);           // exactly these characters
CharSet charRange(unsigned char lo, unsigned char hi);  // lo..hi inclusive

struct DfaState {
    int id = 0;                          // index in Automaton::states
    std::string name;                    // e.g. "IDENT", "STR_BODY"
    bool accepting = false;              // member of F
    TokenKind token = TokenKind::None;   // token produced when accepting
    // Message used when the lexer gets stuck in this (non-accepting) state,
    // e.g. "unterminated string literal". Empty -> generic message.
    std::string errorHint;
    // When true the error is reported at the start of the lexeme (e.g. the
    // opening quote); otherwise at the character that had no transition.
    bool errorAtLexemeStart = false;
};

struct DfaTransition {
    int from = 0;
    int to = 0;
    CharSet chars;      // the input symbols that take this transition
    std::string label;  // human-readable label for the diagram, e.g. "[0-9]"
};

struct Automaton {
    int id = 0;
    std::string name;
    std::string description;
    std::vector<DfaState> states;
    std::vector<DfaTransition> transitions;
    int start = 0;

    // delta(state, c): the next state, or -1 if no transition exists.
    int next(int state, unsigned char c) const;

    // Checks the structure: state ids equal their indices, start/transition
    // endpoints exist, and the automaton is deterministic (no two transitions
    // leaving the same state share an input byte). Returns false and fills `why`.
    bool validate(std::string* why) const;

    // Text listing of the 5-tuple and the transition table (for the GUI/report).
    std::string formalDefinition() const;
};

// Built-in automata. All recognise MiniPy-style tokens; the variants omit some
// transitions so the effect of selecting a different automaton is visible.
enum class AutomatonTemplate {
    MiniPyStandard,    // full MiniPy lexicon (the default)
    MiniPyNoComments,  // no '#' transitions: a comment is a lexical error
    MiniPyNoStrings    // no '"' transitions: a string literal is a lexical error
};

Automaton makeAutomaton(AutomatonTemplate t, int id);
const char* templateName(AutomatonTemplate t);

// Fixed-capacity array of automaton structures, keyed by unique ID.
class AutomatonStore {
public:
    static constexpr int kCapacity = 16;

    enum class Result { Ok, DuplicateId, NotFound, Full, InvalidId, InvalidAutomaton };

    // Inserts a copy of `a`. Fails on id <= 0, a duplicate id, a full array, or
    // an automaton that is not a valid DFA (details in *why).
    Result insert(const Automaton& a, std::string* why = nullptr);

    // Removes the automaton with this id (later entries shift left).
    Result remove(int id);

    // Linear search by id. Returns nullptr when no automaton has this id.
    const Automaton* find(int id) const;
    int indexOf(int id) const;

    int count() const { return count_; }
    const Automaton& at(int index) const { return items_[index]; }

private:
    Automaton items_[kCapacity];  // the "array of structures"
    int count_ = 0;
};

const char* storeResultText(AutomatonStore::Result r);

}  // namespace minipy
