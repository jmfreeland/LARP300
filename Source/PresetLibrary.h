// Local preset library and favorites, stored as JSON files on this computer.
//   ~/Library/Application Support/LARP300/Library/<name>.json   one file per saved preset
//   ~/Library/Application Support/LARP300/favorites.json        starred factory + saved presets
// A saved preset is a snapshot of the 300's running state, captured parameter by parameter:
// the factory/register setup it started from, config and effect selections, every Setup and
// Mod parameter, and every parameter of the running effect(s). Recall reloads the base setup,
// reselects config/effects, then sends every value back.
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace m300
{
struct UserPreset
{
    juce::String name, notes;
    juce::Time created;
    int baseSetup = -1;               // Run 0 index the snapshot was taken over
    int config = 0;                   // Setup 12
    int effA = -1, effB = -1;         // Setup 13 / 14 (effect select index)
    int algA = -1, algB = -1;         // algorithm running on each machine
    std::map<int, int> values;        // DeviceLink::key (domain << 8 | param) -> value; Setup, Mod, Effect domains
    juce::File file;                  // where it lives (empty until saved)

    juce::var toVar() const;
    static std::optional<UserPreset> fromVar (const juce::var&);

    int value (int domain, int param, int fallback = -1) const;
    int count (int domain) const;
};

class PresetLibrary
{
public:
    explicit PresetLibrary (juce::File root = defaultRoot());   // root holds Library/ and favorites.json
    static juce::File defaultRoot();

    juce::File directory() const { return root.getChildFile ("Library"); }

    void scan();                                          // re-read the Library folder
    const std::vector<UserPreset>& presets() const { return items; } // sorted by name
    int indexOf (const juce::File&) const;

    // Saves to a new file (name made unique) or over preset.file if set. Returns the file, or {} on failure.
    juce::File save (UserPreset& preset);
    bool remove (const UserPreset&);
    bool rename (const UserPreset&, const juce::String& newName);

    // Favorites, keyed "S305" (setup preset number), "E615" (effect preset number), "U<file name>".
    static juce::String setupKey (int number)  { return "S" + juce::String (number); }
    static juce::String effectKey (int number) { return "E" + juce::String (number); }
    static juce::String userKey (const UserPreset& p) { return "U" + p.file.getFileName(); }
    bool isFavorite (const juce::String& key) const { return favorites.count (key) > 0; }
    void setFavorite (const juce::String& key, bool on);
    void toggleFavorite (const juce::String& key) { setFavorite (key, ! isFavorite (key)); }

    juce::uint32 version() const { return changes; }      // bumps on every change (for UI refresh)
    bool useTrash = true;                                 // remove() moves files to the Trash (tests: delete)

private:
    void loadFavorites();
    void saveFavorites() const;

    juce::File root;
    std::vector<UserPreset> items;
    std::set<juce::String> favorites;
    juce::uint32 changes = 0;
};
} // namespace m300
