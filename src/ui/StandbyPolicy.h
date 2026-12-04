#pragma once
#include <chrono>

namespace book {
/** Production delays; tests may inject shorter timings without changing SANE. */
struct StandbyTiming {
    std::chrono::milliseconds idle = std::chrono::minutes(5);
    std::chrono::milliseconds armRetry = std::chrono::seconds(30);
    std::chrono::milliseconds disarmRetry = std::chrono::seconds(5);
};

/** Host-only idle policy, owned by the serialized worker.
 * The remembered arm is only a UI hint; the backend verifies each action.
 * Only DEVICE_BUSY (before material changes) warrants a bounded retry.
 */
class StandbyPolicy {
public:
    using Time = std::chrono::steady_clock::time_point;
    enum class Action { None, Arm, Disarm };
    explicit StandbyPolicy(StandbyTiming timing = {}) : timing_(timing) {}
    bool observe(unsigned connection, Time now) {
        if (connection == connection_) return false;
        connection_ = connection;
        cancelPending();
        if (connection) rested(now);
        return true;
    }
    void rested(Time now) {
        idleSince_ = now;
        armed_ = false;
        attempted_ = false;
        armRefused_ = false;
        cancelPending();
    }
    bool automatic(bool enabled) {
        if (automatic_ == enabled) return false;
        cancelPending();
        // Explicit opt-out disarms even a timer inherited from another client.
        if (!enabled && connection_) {
            pending_ = Action::Disarm;
            due_ = Time::min();
            retries_ = 3;
        }
        if (enabled) {
            attempted_ = false;
            armRefused_ = false;
        }
        automatic_ = enabled;
        return true;
    }
    Action next(Time now) {
        if (!connection_) return Action::None;
        if (pending_ != Action::None) {
            if (now < due_) return Action::None;
            const auto action = pending_;
            pending_ = Action::None;
            return action;
        }
        if (automatic_ && !armed_ && !attempted_ && now - idleSince_ >= timing_.idle) {
            attempted_ = true;
            retries_ = 1;
            return Action::Arm;
        }
        return Action::None;
    }
    void confirmed(Action action) {
        armed_ = action == Action::Arm;
        cancelPending();
    }
    /// Returns true only when another attempt has been scheduled.
    bool failed(Action action, bool busy, Time now) {
        if (busy && retries_ > 0 && connection_) {
            --retries_;
            pending_ = action;
            due_ = now + (action == Action::Arm ? timing_.armRetry : timing_.disarmRetry);
            return true;
        }
        cancelPending();
        if (action == Action::Arm) armRefused_ = true;
        return false;
    }
    bool armed() const { return armed_; }
    bool available() const { return connection_ != 0; }
    /** Closing may arm immediately, but must not repeat a permanent refusal
     * or accelerate an automatic retry. A pending explicit opt-out gets
     * one final bounded attempt before the handle is closed.
     */
    Action closing(bool enabled) {
        automatic(enabled);
        if (!connection_) return Action::None;
        if (enabled)
            return armRefused_ || pending_ == Action::Arm ? Action::None : Action::Arm;
        return pending_ == Action::Disarm ? Action::Disarm : Action::None;
    }
private:
    void cancelPending() { pending_ = Action::None; retries_ = 0; }
    StandbyTiming timing_;
    Time idleSince_{}, due_{};
    unsigned connection_ = 0;
    unsigned retries_ = 0;
    Action pending_ = Action::None;
    bool automatic_ = false;
    bool armed_ = false;
    bool attempted_ = false;
    bool armRefused_ = false;
};
}
