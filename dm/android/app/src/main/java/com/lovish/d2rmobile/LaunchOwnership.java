package com.lovish.d2rmobile;

/** Ordinary launches only record entry; the opt-in subclass installs a guard. */
final class LaunchOwnership {
    private boolean entered;
    private Runnable invalidator;

    synchronized boolean fresh() { return !entered; }

    synchronized boolean ordinary() {
        if (invalidator != null) { invalidator.run(); return false; }
        entered = true;
        return true;
    }

    synchronized boolean claim(Runnable onInvalid) {
        if (entered || onInvalid == null) return false;
        entered = true;
        invalidator = onInvalid;
        return true;
    }

    synchronized void newIntent() {
        if (invalidator != null) invalidator.run();
    }
}
