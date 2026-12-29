#pragma once

namespace evening {
// In-memory policy model only. A future bootloader adapter owns durable state.
class Trial {
public:
    enum class State { stable, staged, testing };
    State state() const { return phase; }
    char running() const { return phase == State::testing ? alternate() : good; }
    char confirmed() const { return good; }

    bool stage() {
        if (phase != State::stable) return false;
        phase = State::staged;
        return true;
    }

    void reset() {
        // A reset during testing abandons the trial. Only confirm() changes
        // the known-good slot, so rollback requires no additional state.
        phase = phase == State::staged ? State::testing : State::stable;
    }

    bool confirm() {
        if (phase != State::testing) return false;
        good = alternate();
        phase = State::stable;
        return true;
    }

private:
    char alternate() const { return good == 'A' ? 'B' : 'A'; }
    char good = 'A';
    State phase = State::stable;
};
}
