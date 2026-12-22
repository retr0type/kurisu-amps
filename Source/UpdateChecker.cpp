#include "UpdateChecker.h"

namespace
{
    constexpr juce::int64 kThrottleMs = 24 * 60 * 60 * 1000;   // one check per day
    const char* const kApiUrl = "https://api.github.com/repos/retr0type/kurisu-amps/releases/latest";
    const char* const kReleasesPage = "https://github.com/retr0type/kurisu-amps/releases";

    // The same PropertiesFile the JUCE standalone wrapper builds
    // its settings with (see HaleAudioProcessor::
    // migrateLegacyStandaloneState for the matching options): one
    // per-machine file, shared by every host, so the 24 h throttle
    // and the cached result are machine-global rather than
    // per-project. Read/written on the message thread only.
    juce::PropertiesFile& updateCache()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = "Kurisu";
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        static juce::PropertiesFile cache (options.getDefaultFile(), options);
        return cache;
    }

    const char* const kKeyLastCheck = "kurisuUpdateLastCheckMs";
    const char* const kKeyVersion   = "kurisuUpdateLatestVersion";
    const char* const kKeyUrl       = "kurisuUpdateReleaseUrl";
}

//==============================================================================
UpdateChecker::UpdateChecker() : juce::Thread ("KurisuUpdateCheck") {}
UpdateChecker::~UpdateChecker() { stopThread (4000); }

const char* UpdateChecker::releasesPageUrl() { return kReleasesPage; }

//==============================================================================
// Pure logic

bool UpdateChecker::parseVersion (const juce::String& text,
                                  int& major, int& minor, int& patch)
{
    major = minor = patch = 0;
    auto t = text.trim();
    if (t.startsWith ("v") || t.startsWith ("V"))
        t = t.substring (1);
    if (t.isEmpty())
        return false;

    juce::StringArray parts;
    parts.addTokens (t, ".", "");
    if (parts.size() < 1 || parts.size() > 3)
        return false;

    int values[3] = { 0, 0, 0 };
    for (int i = 0; i < parts.size(); ++i)
    {
        const auto p = parts[i].trim();
        if (p.isEmpty() || ! p.containsOnly ("0123456789"))
            return false;
        values[i] = p.getIntValue();
    }
    major = values[0]; minor = values[1]; patch = values[2];
    return true;
}

int UpdateChecker::compareVersions (const juce::String& a, const juce::String& b)
{
    int aMaj = 0, aMin = 0, aPat = 0, bMaj = 0, bMin = 0, bPat = 0;
    const bool aOk = parseVersion (a, aMaj, aMin, aPat);
    const bool bOk = parseVersion (b, bMaj, bMin, bPat);
    if (aOk != bOk)
        return aOk ? 1 : -1;
    if (! aOk)
        return 0;
    if (aMaj != bMaj) return aMaj > bMaj ? 1 : -1;
    if (aMin != bMin) return aMin > bMin ? 1 : -1;
    if (aPat != bPat) return aPat > bPat ? 1 : -1;
    return 0;
}

juce::String UpdateChecker::parseLatestTag (const juce::String& jsonBody)
{
    const auto parsed = juce::JSON::parse (jsonBody);
    if (auto* obj = parsed.getDynamicObject())
        return obj->getProperty ("tag_name").toString().trim();
    return {};
}

juce::String UpdateChecker::parseLatestUrl (const juce::String& jsonBody)
{
    const auto parsed = juce::JSON::parse (jsonBody);
    if (auto* obj = parsed.getDynamicObject())
        return obj->getProperty ("html_url").toString().trim();
    return {};
}

UpdateChecker::Status UpdateChecker::decide (const juce::String& currentVersion,
                                             const juce::String& latestTag,
                                             juce::String& outLatestVersion)
{
    outLatestVersion.clear();
    int maj = 0, min = 0, pat = 0;
    if (! parseVersion (latestTag, maj, min, pat))
        return Status::unknown;

    outLatestVersion = juce::String (maj) + "." + juce::String (min) + "." + juce::String (pat);
    return compareVersions (latestTag, currentVersion) > 0 ? Status::updateAvailable
                                                            : Status::upToDate;
}

//==============================================================================
// Live check

void UpdateChecker::deliver (Status status, const juce::String& version, const juce::String& url)
{
    if (onStatus)
        onStatus (status, version, url);
}

void UpdateChecker::checkIfNeeded()
{
    jassert (juce::MessageManager::getInstance()->isThisTheMessageThread());

    auto& cache = updateCache();
    const auto cachedVersion = cache.getValue (kKeyVersion);
    const auto cachedUrl     = cache.getValue (kKeyUrl);
    const auto lastCheck     = cache.getValue (kKeyLastCheck).getLargeIntValue();
    const auto now           = juce::Time::currentTimeMillis();

    // The cached result applies the moment About opens, however old
    // it is — a stale "update available" is still true, and a stale
    // "up to date" is refreshed by the fetch below when due.
    if (cachedVersion.isNotEmpty())
    {
        juce::String normalised;
        const auto status = decide (KURISU_VERSION_STRING, cachedVersion, normalised);
        if (status != Status::unknown)
            deliver (status, normalised, cachedUrl);
    }

    if (fetchInFlight)
        return;
    if (lastCheck > 0 && now - lastCheck < kThrottleMs)
        return;

    fetchInFlight = true;
    startThread (juce::Thread::Priority::background);
}

void UpdateChecker::run()
{
    // One anonymous GET. JUCE_USE_CURL=0, so JUCE's URL uses the
    // native platform backends (WinHTTP / NSURLSession) — no new
    // dependency, and in a sandboxed host the stream simply fails
    // to open, which handleFetchResult treats as silence.
    juce::String body;
    bool ok = false;
    {
        const juce::URL url (kApiUrl);
        const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                 .withConnectionTimeoutMs (4000)
                                 .withExtraHeaders ("User-Agent: Kurisu\r\n"
                                                    "Accept: application/vnd.github+json");
        if (auto stream = url.createInputStream (options))
        {
            // Read in chunks so a hung connection cannot outlive
            // the checker by more than the stream's own timeouts.
            juce::MemoryBlock block;
            char buffer[4096];
            while (! threadShouldExit())
            {
                const int n = stream->read (buffer, sizeof (buffer));
                if (n < 0)
                    break;
                if (n == 0)
                {
                    if (stream->isExhausted())
                    {
                        ok = true;
                        break;
                    }
                    wait (20);
                    continue;
                }
                block.append (buffer, (size_t) n);
                if (stream->isExhausted())
                {
                    ok = true;
                    break;
                }
            }
            body = block.toString();
        }
    }

    auto self = juce::WeakReference<UpdateChecker> (this);
    juce::MessageManager::callAsync ([self, body, ok]
    {
        if (auto* checker = self.get())
            checker->handleFetchResult (body, ok);
    });
}

void UpdateChecker::handleFetchResult (const juce::String& jsonBody, bool fetchOk)
{
    fetchInFlight = false;

    // The throttle stamps EVERY completed attempt, success or
    // failure: one check per day per machine means exactly that,
    // and an offline machine must not re-try on every About open.
    auto& cache = updateCache();
    cache.setValue (kKeyLastCheck, juce::String (juce::Time::currentTimeMillis()));

    if (! fetchOk)
    {
        cache.saveIfNeeded();
        return;   // silent: whatever the cache said (if anything) stands
    }

    const auto tag = parseLatestTag (jsonBody);
    juce::String normalised;
    const auto status = decide (KURISU_VERSION_STRING, tag, normalised);
    if (status == Status::unknown)
    {
        cache.saveIfNeeded();
        return;   // malformed response: silence, keep any old cache
    }

    cache.setValue (kKeyVersion, normalised);
    cache.setValue (kKeyUrl, parseLatestUrl (jsonBody));
    cache.saveIfNeeded();
    deliver (status, normalised, cache.getValue (kKeyUrl));
}
