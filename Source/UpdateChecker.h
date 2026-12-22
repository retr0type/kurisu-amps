#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/** Fix 41 (Kurisu 1.4.1): the About page's "new version available"
    check.

    Design (Chris's, parked 2026-12-22, built for 1.4.1):
      - The check runs ONLY when the About page opens — never at
        plugin launch, never on a timer.
      - At most one network request per machine per 24 hours. The
        last-check time and the last result persist in the same
        PropertiesFile the standalone wrapper uses for its settings
        (Kurisu.settings), so the throttle holds across hosts and
        restarts.
      - One anonymous GET to the GitHub releases API on a background
        thread, a few seconds' timeout, result posted back to the
        message thread. Nothing ever downloads or installs itself;
        the About page merely shows a link.
      - EVERY failure is silent: offline machines, sandboxed hosts
        that block the network (Logic/GarageBand can), GitHub being
        down — the About page just shows its plain version line,
        exactly as 1.4.0 did. The feature is incapable of delaying
        the About page or the plugin load: the fetch is async and
        the cached result is applied without touching the network.

    The parse / compare / decide logic is static and pure so the
    verification harness can drive it with stubbed inputs; the
    network is never exercised there.
*/
class UpdateChecker : private juce::Thread
{
public:
    enum class Status
    {
        unknown = 0,      // no result (yet / ever): show nothing extra
        upToDate,         // latest release <= this build
        updateAvailable   // latest release > this build
    };

    UpdateChecker();
    ~UpdateChecker() override;

    //==========================================================================
    // Pure logic (harness-tested).

    /** Parses "1.4.1" / "v1.4.1" / "1.4" into components. Missing
        trailing components read as 0 ("1.4" == "1.4.0"). Returns
        false for anything that is not 1-3 dot-separated numbers. */
    static bool parseVersion (const juce::String& text,
                              int& major, int& minor, int& patch);

    /** Numeric semver comparison (NOT lexicographic: 1.10 > 1.9).
        Returns -1, 0 or 1; an unparseable side sorts below a
        parseable one, two unparseable sides compare equal. */
    static int compareVersions (const juce::String& a, const juce::String& b);

    /** Extracts tag_name / html_url from a GitHub releases JSON
        body. Returns an empty string when absent or malformed. */
    static juce::String parseLatestTag (const juce::String& jsonBody);
    static juce::String parseLatestUrl (const juce::String& jsonBody);

    /** The state decision: updateAvailable only when the tag is a
        valid version strictly newer than currentVersion; upToDate
        when it is valid and not newer; unknown when the tag is
        empty or malformed. On updateAvailable, outLatestVersion
        receives the tag normalised (leading "v" stripped). */
    static Status decide (const juce::String& currentVersion,
                          const juce::String& latestTag,
                          juce::String& outLatestVersion);

    //==========================================================================
    // Live check (message thread calls only).

    /** Called when the About page opens. Applies the cached result
        immediately (if any) and, when the cache is older than 24 h,
        starts ONE background fetch. Never blocks. */
    void checkIfNeeded();

    /** Delivered on the message thread whenever a status becomes
        known (cached or freshly fetched): (status, latestVersion,
        releaseUrl). latestVersion/releaseUrl are only meaningful
        for updateAvailable. */
    std::function<void (Status, const juce::String&, const juce::String&)> onStatus;

    static const char* releasesPageUrl();

private:
    void run() override;
    void deliver (Status status, const juce::String& version, const juce::String& url);
    void handleFetchResult (const juce::String& jsonBody, bool fetchOk);

    bool fetchInFlight = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE (UpdateChecker)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateChecker)
};
