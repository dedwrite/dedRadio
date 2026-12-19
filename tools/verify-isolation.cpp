#include <cstdio>
#include <cstring>
#include "IsolationPolicy.h"

using spotify_radio::IsolationAction;
using spotify_radio::IsolationFacts;
using spotify_radio::IsolationDecision;
using spotify_radio::decideIsolation;

namespace {
int failures = 0;

IsolationFacts safeFacts() {
    IsolationFacts facts;
    facts.enabled = true;
    facts.supportedSource = true;
    facts.configuredRoute = true;
    facts.providerActive = true;
    facts.sessionsComplete = true;
    return facts;
}

void expect(const char* name, const IsolationFacts& facts, IsolationAction action, const char* reason, const char* mode) {
    const IsolationDecision decision = decideIsolation(facts);
    const bool ok = decision.action == action && std::strcmp(decision.reason, reason) == 0 &&
        std::strcmp(decision.mode, mode) == 0;
    std::printf("%s %s (%s)\n", ok ? "PASS" : "FAIL", name, decision.reason);
    if (!ok) ++failures;
}
}

int main() {
    expect("dedicated unmuted Spotify/YTM endpoint is isolated", safeFacts(), IsolationAction::Apply,
           "dedicated_unmuted_source", "verified-muted");
    {
        auto facts = safeFacts();
        facts.alreadyMuted = true;
        expect("already muted endpoint is left unchanged", facts, IsolationAction::AlreadyMuted, "already_muted", "already-muted");
    }
    {
        auto facts = safeFacts();
        facts.enabled = false;
        expect("configuration can disable automatic isolation", facts, IsolationAction::Disabled,
               "disabled_by_configuration", "disabled");
    }
    {
        auto facts = safeFacts();
        facts.supportedSource = false;
        expect("folder/external modes are not touched", facts, IsolationAction::NotApplicable, "unsupported_source", "not-applicable");
    }
    {
        auto facts = safeFacts();
        facts.sessionsComplete = false;
        expect("unverified sessions block isolation", facts, IsolationAction::Blocked, "sessions_unverified", "warning");
    }
    {
        auto facts = safeFacts();
        facts.configuredRoute = false;
        expect("unconfirmed route is never muted", facts, IsolationAction::Blocked, "unconfirmed_route", "warning");
    }
    {
        auto facts = safeFacts();
        facts.isGameOutput = true;
        expect("game output is never muted", facts, IsolationAction::Blocked, "endpoint_is_game_output", "warning");
    }
    {
        auto facts = safeFacts();
        facts.isDefault = true;
        expect("Windows default output is never muted", facts, IsolationAction::Blocked, "endpoint_is_windows_default", "warning");
    }
    {
        auto facts = safeFacts();
        facts.providerActive = false;
        expect("inactive provider blocks isolation", facts, IsolationAction::Blocked, "provider_not_active", "warning");
    }
    {
        auto facts = safeFacts();
        facts.foreignActive = true;
        expect("shared endpoint is never muted", facts, IsolationAction::Blocked, "endpoint_shared", "warning");
    }
    {
        auto facts = safeFacts();
        facts.foreignActive = true;
        facts.isDefault = true;
        facts.isGameOutput = true;
        facts.enabled = false;
        expect("unsafe endpoint remains blocked even when disabled", facts, IsolationAction::Blocked, "endpoint_is_game_output", "warning");
    }
    {
        auto facts = safeFacts();
        facts.alreadyMuted = true;
        facts.enabled = false;
        expect("disabled option does not claim an already muted endpoint", facts, IsolationAction::AlreadyMuted, "already_muted", "already-muted");
    }
    if (failures) {
        std::printf("Isolation policy: %d FAILED\n", failures);
        return 1;
    }
    std::puts("Isolation policy: 12 checks passed");
    return 0;
}
