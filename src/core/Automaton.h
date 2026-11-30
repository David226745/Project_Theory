#pragma once

#include <bitset>
#include <string>
#include <vector>

#include "Token.h"

namespace minipy {

using CharSet = std::bitset<256>;

CharSet charsOf(const std::string& chars);
CharSet charRange(unsigned char lo, unsigned char hi);

struct DfaState {
    int id = 0;
    std::string name;
    bool accepting = false;
    TokenKind token = TokenKind::None;
    std::string errorHint;
    bool errorAtLexemeStart = false;
};

struct DfaTransition {
    int from = 0;
    int to = 0;
    CharSet chars;
    std::string label;
};

struct Automaton {
    int id = 0;
    std::string name;
    std::string description;
    std::vector<DfaState> states;
    std::vector<DfaTransition> transitions;
    int start = 0;

    int next(int state, unsigned char c) const;

    bool validate(std::string* why) const;

    std::string formalDefinition() const;
};

enum class AutomatonTemplate {
    MiniPyStandard,
    MiniPyNoComments,
    MiniPyNoStrings
};

Automaton makeAutomaton(AutomatonTemplate t, int id);
const char* templateName(AutomatonTemplate t);

class AutomatonStore {
public:
    static constexpr int kCapacity = 16;

    enum class Result { Ok, DuplicateId, NotFound, Full, InvalidId, InvalidAutomaton };

    Result insert(const Automaton& a, std::string* why = nullptr);

    Result remove(int id);

    const Automaton* find(int id) const;
    int indexOf(int id) const;

    int count() const { return count_; }
    const Automaton& at(int index) const { return items_[index]; }

private:
    // array of structures, each with a unique ID
    Automaton items_[kCapacity];
    int count_ = 0;
};

const char* storeResultText(AutomatonStore::Result r);

}
