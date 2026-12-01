#include "PresetLibrary.h"

namespace m300
{
namespace
{
constexpr int kFormatVersion = 1;
const char* const kFormat = "LARP300 preset";

// domain number -> JSON group name (Setup 2, EffectA 3, EffectB 4, ModA 5, ModB 6)
const std::pair<int, const char*> kGroups[] { { 2, "setup" }, { 3, "effectA" }, { 4, "effectB" }, { 5, "modA" }, { 6, "modB" } };

int key (int domain, int param) { return (domain << 8) | (param & 0xFF); }
} // namespace

// ---------------------------------------------------------------- UserPreset
juce::var UserPreset::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", kFormat);
    o->setProperty ("version", kFormatVersion);
    o->setProperty ("name", name);
    o->setProperty ("notes", notes);
    o->setProperty ("created", created.toISO8601 (true));
    o->setProperty ("baseSetup", baseSetup);
    o->setProperty ("config", config);
    o->setProperty ("effectSelectA", effA);
    o->setProperty ("effectSelectB", effB);
    o->setProperty ("algorithmA", algA);
    o->setProperty ("algorithmB", algB);

    auto* params = new juce::DynamicObject();
    for (auto& [domain, group] : kGroups)
    {
        auto* g = new juce::DynamicObject();
        for (auto& [k, v] : values)
            if ((k >> 8) == domain) g->setProperty (juce::String (k & 0xFF), v);
        if (! g->getProperties().isEmpty()) params->setProperty (group, juce::var (g));
        else delete g;
    }
    o->setProperty ("params", juce::var (params));
    return juce::var (o);
}

std::optional<UserPreset> UserPreset::fromVar (const juce::var& v)
{
    if (! v.isObject() || v["format"].toString() != kFormat) return std::nullopt;
    if ((int) v["version"] > kFormatVersion) return std::nullopt;
    UserPreset p;
    p.name = v["name"].toString();
    p.notes = v["notes"].toString();
    p.created = juce::Time::fromISO8601 (v["created"].toString());
    auto getInt = [&v] (const char* id, int fb) { return v.hasProperty (id) ? (int) v[id] : fb; };
    p.baseSetup = getInt ("baseSetup", -1);
    p.config = getInt ("config", 0);
    p.effA = getInt ("effectSelectA", -1);
    p.effB = getInt ("effectSelectB", -1);
    p.algA = getInt ("algorithmA", -1);
    p.algB = getInt ("algorithmB", -1);
    if (p.baseSetup < 0 || ! juce::isPositiveAndBelow (p.config, 4)) return std::nullopt;

    const auto params = v["params"];
    for (auto& [domain, group] : kGroups)
        if (auto* g = params[group].getDynamicObject())
            for (auto& prop : g->getProperties())
            {
                const int param = prop.name.toString().getIntValue();
                if (juce::isPositiveAndBelow (param, 128)) p.values[key (domain, param)] = (int) prop.value;
            }
    return p;
}

int UserPreset::value (int domain, int param, int fallback) const
{
    auto it = values.find (key (domain, param));
    return it == values.end() ? fallback : it->second;
}

int UserPreset::count (int domain) const
{
    int n = 0;
    for (auto& kv : values) n += (kv.first >> 8) == domain ? 1 : 0;
    return n;
}

// ---------------------------------------------------------------- PresetLibrary
juce::File PresetLibrary::defaultRoot()
{
    // tests and tools point this elsewhere so they never touch the real library
    const auto env = juce::SystemStats::getEnvironmentVariable ("LARP300_LIBRARY_ROOT", {});
    if (env.isNotEmpty()) return juce::File (env);
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
        .getChildFile ("Application Support")
#endif
        .getChildFile ("LARP300");
}

PresetLibrary::PresetLibrary (juce::File r) : root (std::move (r))
{
    loadFavorites();
    scan();
}

void PresetLibrary::scan()
{
    items.clear();
    for (const auto& f : directory().findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        if (auto p = UserPreset::fromVar (juce::JSON::parse (f)))
        {
            p->file = f;
            if (p->name.isEmpty()) p->name = f.getFileNameWithoutExtension();
            items.push_back (std::move (*p));
        }
    }
    std::sort (items.begin(), items.end(), [] (const UserPreset& a, const UserPreset& b)
    {
        const int c = a.name.compareNatural (b.name);
        return c != 0 ? c < 0 : a.file.getFileName() < b.file.getFileName();
    });
    ++changes;
}

int PresetLibrary::indexOf (const juce::File& f) const
{
    for (size_t i = 0; i < items.size(); ++i)
        if (items[i].file == f) return (int) i;
    return -1;
}

juce::File PresetLibrary::save (UserPreset& p)
{
    if (! directory().createDirectory()) return {};
    if (p.name.trim().isEmpty()) p.name = "Untitled";
    if (p.created == juce::Time()) p.created = juce::Time::getCurrentTime();
    auto f = p.file;
    if (f == juce::File())
    {
        auto stem = juce::File::createLegalFileName (p.name.trim()).trim();
        if (stem.isEmpty()) stem = "Preset";
        f = directory().getNonexistentChildFile (stem, ".json", false);
    }
    if (! f.replaceWithText (juce::JSON::toString (p.toVar()))) return {};
    p.file = f;
    scan();
    return f;
}

bool PresetLibrary::remove (const UserPreset& p)
{
    if (! p.file.existsAsFile()) return false;
    const auto fav = userKey (p);
    if (! (useTrash && p.file.moveToTrash()) && ! p.file.deleteFile()) return false;
    if (favorites.erase (fav) > 0) saveFavorites();
    scan();
    return true;
}

bool PresetLibrary::rename (const UserPreset& p, const juce::String& newName)
{
    const int i = indexOf (p.file);
    if (i < 0 || newName.trim().isEmpty()) return false;
    auto copy = items[(size_t) i];
    copy.name = newName.trim();
    return save (copy) != juce::File();    // keeps the file name (and so the favorite key)
}

void PresetLibrary::setFavorite (const juce::String& k, bool on)
{
    const bool changed = on ? favorites.insert (k).second : favorites.erase (k) > 0;
    if (! changed) return;
    saveFavorites();
    ++changes;
}

void PresetLibrary::loadFavorites()
{
    favorites.clear();
    const auto v = juce::JSON::parse (root.getChildFile ("favorites.json"));
    if (auto* a = v["favorites"].getArray())
        for (auto& k : *a) favorites.insert (k.toString());
}

void PresetLibrary::saveFavorites() const
{
    juce::Array<juce::var> a;
    for (auto& k : favorites) a.add (k);
    auto* o = new juce::DynamicObject();
    o->setProperty ("favorites", a);
    root.createDirectory();
    root.getChildFile ("favorites.json").replaceWithText (juce::JSON::toString (juce::var (o)));
}
} // namespace m300
