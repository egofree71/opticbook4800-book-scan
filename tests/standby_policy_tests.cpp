// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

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
    require(policy.next(start+10min)==Action::None && policy.closing()==Action::None,
            "no action when absent");
    policy.observe(1,start);
    require(policy.next(start+299s)==Action::None,"not yet idle");
    require(policy.next(start+300s)==Action::Arm,"automatic arm at five minutes");
    policy.confirmed();
    require(policy.next(start+400s)==Action::None,"no repeated arming");
    policy.observe(0,start+600s);
    require(!policy.available() && policy.armed() && policy.next(start+601s)==Action::None &&
            policy.closing()==Action::None,"absence retains possible standby; no software wake");
    policy.observe(2,start+605s);
    require(policy.available() && !policy.armed() && policy.next(start+904s)==Action::None &&
            policy.next(start+905s)==Action::Arm,"wake resets monotone origin");
    require(policy.failed(true,start+905s),"busy arm schedules one retry");
    require(policy.closing()==Action::None && policy.next(start+934s)==Action::None &&
            policy.next(start+935s)==Action::Arm,"arm retry after 30 seconds; close cannot accelerate");
    require(!policy.failed(true,start+935s) && policy.next(start+1500s)==Action::None &&
            policy.closing()==Action::None,"arm retry exhausted");
    policy.rested(start+1500s);
    require(policy.next(start+1799s)==Action::None && policy.next(start+1800s)==Action::Arm,
            "five minutes after complete release");
    require(!policy.failed(false,start+1800s) && policy.next(start+2000s)==Action::None &&
            policy.closing()==Action::None,"permanent refusal not repeated");
    policy.observe(3,start+2001s);
    require(!policy.armed() && policy.next(start+2002s)==Action::None && policy.closing()==Action::Arm,
            "unobserved USB gap resets idle; close arms immediately");
    policy.confirmed();
    require(policy.closing()==Action::Arm,"close keeps existing arm via idempotent backend");
    StandbyPolicy retry;
    retry.observe(1,start);
    require(retry.next(start+300s)==Action::Arm && retry.failed(true,start+300s),"retry scheduled");
    retry.rested(start+301s);
    require(retry.next(start+330s)==Action::None,"acquisition cancels retry");
    require(retry.next(start+601s)==Action::Arm && retry.failed(true,start+601s),"new episode");
    retry.observe(2,start+602s);
    require(retry.next(start+631s)==Action::None,"new connection cancels retry");
    require(retry.next(start+902s)==Action::Arm,"new connection deadline");
    retry.rested(start+903s);
    require(!retry.failed(false,start+903s) &&
            retry.next(start+1204s)==Action::None && retry.closing()==Action::None,
            "failed scanner cycle suppresses timed and close arm");
    retry.rested(start+1205s);
    require(retry.next(start+1505s)==Action::Arm,"successful cycle restores idle policy");
    std::cout << "Standby policy tests passed\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
