/** @file @brief Fake-clock tests of the frontend idle policy; no Qt or hardware needed. */
#include "StandbyPolicy.h"
#include <chrono>
#include <iostream>
#include <stdexcept>

using book::StandbyPolicy;
using Action = StandbyPolicy::Action;
using namespace std::chrono_literals;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
int main() try {
    const StandbyPolicy::Time start{};
    StandbyPolicy policy;
    policy.observe(1, start);
    require(policy.next(start+10min)==Action::None, "disabled by default");
    policy.automatic(true);
    require(policy.next(start+1min)==Action::None, "no inspection");
    require(policy.next(start+299s)==Action::None, "not yet idle");
    require(policy.next(start+300s)==Action::Arm, "arm at five minutes");
    policy.confirmed(Action::Arm);
    require(policy.next(start+400s)==Action::None, "no repeated arming");
    policy.automatic(false);
    require(policy.next(start+401s)==Action::Disarm, "disable during pre-standby");
    policy.confirmed(Action::Disarm);
    require(policy.next(start+900s)==Action::None, "no arm when disabled");
    policy.automatic(true);
    require(policy.next(start+900s)==Action::Arm, "re-enable after elapsed idle");
    policy.confirmed(Action::Arm);
    require(policy.next(start+901s)==Action::None, "already armed");
    policy.observe(0,start+1000s);
    require(!policy.available() && policy.armed() &&
            policy.next(start+1001s)==Action::None, "absence retains possible standby");
    policy.automatic(false);
    require(policy.closing(false)==Action::None, "do not attempt software wake");
    policy.observe(2,start+1005s);
    require(policy.available() && !policy.armed() &&
            policy.next(start+1005s)==Action::None, "wake resets idle period");
    policy.automatic(true);
    require(policy.next(start+1005s)==Action::None, "no inspection on new attachment");
    require(policy.next(start+1304s)==Action::None &&
            policy.next(start+1305s)==Action::Arm, "wake uses new monotone origin");
    require(policy.failed(Action::Arm, true, start+1305s), "busy arm schedules one retry");
    require(policy.next(start+1334s)==Action::None &&
            policy.next(start+1335s)==Action::Arm, "arm retry after 30 seconds");
    require(!policy.failed(Action::Arm, true, start+1335s) &&
            policy.next(start+2000s)==Action::None, "arm retry exhausted");
    require(policy.closing(true)==Action::None, "closing does not repeat refused arm");
    policy.automatic(false);
    require(policy.next(start+2000s)==Action::Disarm, "disable after possible partial arm");
    for (int i=0; i<3; ++i) {
        const auto now = start+2000s+i*5s;
        require(policy.failed(Action::Disarm, true, now), "busy disarm schedules retry");
        require(policy.next(now+4s)==Action::None &&
                policy.next(now+5s)==Action::Disarm, "disarm retries after five seconds");
    }
    require(!policy.failed(Action::Disarm, true, start+2015s) &&
            policy.next(start+2099s)==Action::None, "disarm retry exhausted");
    policy.automatic(true);
    policy.rested(start+2100s);
    require(policy.next(start+2100s)==Action::None, "scan release restarts idle");
    require(policy.next(start+2399s)==Action::None &&
            policy.next(start+2400s)==Action::Arm, "five minutes after complete release");
    require(!policy.failed(Action::Arm, false, start+2400s), "incompatible arm not retried");
    require(policy.next(start+2409s)==Action::None &&
            policy.closing(true)==Action::None, "permanent arm refusal");
    // A reconnect between polls still has a different identity.
    policy.observe(3,start+2410s);
    require(policy.next(start+2410s)==Action::None && !policy.armed() &&
            policy.next(start+2411s)==Action::None, "unobserved USB gap resets idle");
    require(policy.closing(true)==Action::Arm, "close before host deadline arms immediately");
    policy.confirmed(Action::Arm);
    require(policy.closing(true)==Action::Arm, "close keeps existing arm via idempotent backend");
    require(policy.closing(false)==Action::Disarm, "close applies pending disable");
    policy.observe(0,start+2412s);
    require(policy.closing(true)==Action::None, "close when absent does not open or wake");
    // Cancel retries rather than sending a delayed action to a new session.
    StandbyPolicy retry;
    retry.observe(1,start);
    retry.automatic(true);
    require(retry.next(start+300s)==Action::Arm &&
            retry.failed(Action::Arm,true,start+300s), "retry scheduled");
    retry.automatic(false);
    require(retry.next(start+301s)==Action::Disarm &&
            retry.failed(Action::Disarm,true,start+301s), "preference cancels arm retry");
    retry.automatic(true);
    require(retry.next(start+307s)==Action::Arm, "preference cancels disarm retry");
    require(retry.failed(Action::Arm,true,start+307s), "second idle episode");
    retry.rested(start+308s);
    require(retry.next(start+338s)==Action::None, "acquisition cancels retry");
    require(retry.next(start+608s)==Action::Arm &&
            retry.failed(Action::Arm,true,start+608s), "new arm retry");
    retry.observe(2,start+609s);
    require(retry.next(start+638s)==Action::None, "new connection cancels retry");
    retry.automatic(false);
    require(retry.next(start+639s)==Action::Disarm &&
            !retry.failed(Action::Disarm,false,start+639s) &&
            retry.next(start+700s)==Action::None, "non-busy disarm never retried");
    std::cout << "Standby policy tests passed\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
