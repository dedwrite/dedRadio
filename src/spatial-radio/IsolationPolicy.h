#pragma once

namespace spotify_radio {

// Pure policy shared by the helper, the installer audio check and offline tests.
// Endpoint isolation is only permitted when the selected provider is active on
// one dedicated, explicitly verified non-default endpoint and nothing else is
// using that endpoint. The caller is responsible for excluding the helper's own
// audio session before filling these facts.
struct IsolationFacts {
    bool enabled = true;
    bool supportedSource = false;
    bool configuredRoute = false;
    bool isGameOutput = false;
    bool isDefault = false;
    bool alreadyMuted = false;
    bool providerActive = false;
    bool foreignActive = false;
    bool sessionsComplete = false;
};

enum class IsolationAction {
    NotApplicable,
    Disabled,
    AlreadyMuted,
    Apply,
    Blocked,
};

struct IsolationDecision {
    IsolationAction action = IsolationAction::NotApplicable;
    const char* reason = "unsupported_source";
    const char* mode = "not-applicable";
};

inline IsolationDecision decideIsolation(const IsolationFacts& facts) {
    if (!facts.supportedSource) return {IsolationAction::NotApplicable, "unsupported_source", "not-applicable"};
    if (!facts.sessionsComplete) return {IsolationAction::Blocked, "sessions_unverified", "warning"};
    if (!facts.configuredRoute) return {IsolationAction::Blocked, "unconfirmed_route", "warning"};
    if (facts.isGameOutput) return {IsolationAction::Blocked, "endpoint_is_game_output", "warning"};
    if (facts.isDefault) return {IsolationAction::Blocked, "endpoint_is_windows_default", "warning"};
    if (!facts.providerActive) return {IsolationAction::Blocked, "provider_not_active", "warning"};
    if (facts.foreignActive) return {IsolationAction::Blocked, "endpoint_shared", "warning"};
    if (facts.alreadyMuted) return {IsolationAction::AlreadyMuted, "already_muted", "already-muted"};
    if (!facts.enabled) return {IsolationAction::Disabled, "disabled_by_configuration", "disabled"};
    return {IsolationAction::Apply, "dedicated_unmuted_source", "verified-muted"};
}

} // namespace spotify_radio
