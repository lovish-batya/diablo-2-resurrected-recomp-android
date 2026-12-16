package com.lovish.d2rmobile;

/** Pure process-lifetime policy, also exercised by host tests. */
final class ProbePolicy {
    static final String PACKAGE = "com.lovish.d2rmobile.testprobe";
    static final String ACTION = PACKAGE + ".PROFILE_SCALE";
    static final String KEY = "dmProfileScale";
    enum State { FRESH, NORMAL, ARMED, RUNNING, INVALID }
    enum Decision { ARMED_60, ARMED_75, REJECT }
    private State state = State.FRESH;
    private int scale;
    synchronized boolean ordinaryActivityStarted() {
        if (state != State.FRESH) { state = State.INVALID; return false; }
        state = State.NORMAL;
        return true;
    }
    synchronized Decision arm(boolean debug, String appId, boolean protectedEntry,
                              boolean savedState, boolean envelopeValid, Object value) {
        if (state != State.FRESH || !debug || !PACKAGE.equals(appId) ||
            !protectedEntry || savedState || !envelopeValid || !(value instanceof String)) {
            state = State.INVALID; return Decision.REJECT;
        }
        if ("0.60".equals(value)) scale = 60;
        else if ("0.75".equals(value)) scale = 75;
        else { state = State.INVALID; return Decision.REJECT; }
        state = State.ARMED;
        return scale == 60 ? Decision.ARMED_60 : Decision.ARMED_75;
    }
    synchronized int startNativeOnce(boolean debugEnvAbsent, boolean inputsPrepared, boolean alreadyStarted) {
        if (state != State.ARMED || !debugEnvAbsent || !inputsPrepared || alreadyStarted) {
            state = State.INVALID; return -1;
        }
        state = State.RUNNING;
        return scale;
    }
    synchronized boolean newIntentOrRecreation() { state = State.INVALID; return false; }
    synchronized State state() { return state; }
}
