#pragma once

namespace dusk {
enum class LinkState { absent, current, otherCopy, unrelated, unavailable };
enum class StartAction { create, retarget, remove, unchanged, refuse };
inline StartAction planShortcut(LinkState state,bool enable) {
    switch (state) {
    case LinkState::absent: return enable ? StartAction::create : StartAction::unchanged;
    case LinkState::current: return enable ? StartAction::unchanged : StartAction::remove;
    case LinkState::otherCopy: return enable ? StartAction::retarget : StartAction::refuse;
    default: return StartAction::refuse;
    }
}
inline bool canToggleLogin(LinkState s) {
    return s!=LinkState::unrelated && s!=LinkState::unavailable;
}
inline bool shouldOpen(bool toTray,bool bypass) {return !toTray || bypass;}

// At sign-in the taskbar may appear after our process. Give the shell time
// to accept the icon, then show a window if it would otherwise be unreachable.
struct TrayWait {
    int failures=0;
    static constexpr int limit=6;
    bool attempt(bool success,bool hidden) {
        if (success || !hidden) {failures=0;return false;}
        if (failures<limit+1) ++failures;
        return failures>limit;
    }
};
template<class Store> bool setLogin(Store &store,LinkState expected,bool enable) {
    // Recheck before every change, including one launched from the tray menu.
    const auto actual=store.inspect();
    if (actual!=expected) return false;
    switch (planShortcut(actual,enable)) {
    case StartAction::refuse:return false;
    case StartAction::unchanged:return true;
    case StartAction::create:case StartAction::retarget:
        if (!store.install(actual)) return false;
        break;
    case StartAction::remove:
        if (!store.removeOwned()) return false;
        break;
    }
    return store.inspect()==(enable?LinkState::current:LinkState::absent);
}
template<class Store> bool setTrayPreference(Store &store,bool &value,bool next) {
    if (!store.write(next) || store.read(!next)!=next) return false;
    value=next;
    return true;
}
}
