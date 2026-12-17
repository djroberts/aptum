#include "PresetManager.h"
#include "Parameters.h"
#include "dsp/FxTypes.h"

namespace aptum
{

namespace
{
    const juce::Identifier presetNameProp { "presetName" };
    juce::Identifier macroNameProp (int m) { return "macro" + juce::String (m + 1) + "Name"; }
    constexpr int numMacroNames = 4;
}

juce::File PresetManager::userPresetDirectory()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
               .getChildFile ("Library/Audio/Presets/Gargoyle/Aptum");
   #elif JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Gargoyle/Aptum/Presets");
   #else
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
               .getChildFile (".local/share/Gargoyle/Aptum/Presets");
   #endif
}

std::vector<PresetManager::Entry> PresetManager::scan (const juce::File& root)
{
    std::vector<Entry> entries;
    if (! root.isDirectory())
        return entries;

    for (const auto& f : root.findChildFiles (juce::File::findFiles, true, juce::String ("*") + extension))
    {
        const auto parent = f.getParentDirectory();
        entries.push_back ({ parent == root ? juce::String ("User") : parent.getRelativePathFrom (root),
                             f.getFileNameWithoutExtension(), f });
    }

    std::sort (entries.begin(), entries.end(), [] (const Entry& a, const Entry& b)
    {
        if (const int c = a.category.compareNatural (b.category); c != 0)
            return c < 0;
        return a.name.compareNatural (b.name) < 0;
    });
    return entries;
}

void PresetManager::resetToDefaults()
{
    for (auto* p : apvts.processor.getParameters())
        p->setValueNotifyingHost (p->getDefaultValue());
    for (int m = 0; m < numMacroNames; ++m)
        apvts.state.removeProperty (macroNameProp (m), nullptr);
    for (int s = 0; s < numFxSlots; ++s)
        apvts.state.removeProperty (ParamIDs::fxCurveProp (s), nullptr);
    apvts.state.setProperty (presetNameProp, "Init", nullptr);
}

std::optional<float> PresetManager::parseValue (const juce::RangedAudioParameter& param, const juce::String& text)
{
    const auto t = text.trim();
    if (t.isEmpty())
        return std::nullopt;

    if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (&param))
    {
        for (int i = 0; i < choice->choices.size(); ++i)
            if (choice->choices[i].equalsIgnoreCase (t))
                return (float) i;
        if (! t.containsOnly ("0123456789"))
            return std::nullopt;
        const int i = t.getIntValue();
        return juce::isPositiveAndBelow (i, choice->choices.size()) ? std::optional<float> ((float) i) : std::nullopt;
    }

    if (dynamic_cast<const juce::AudioParameterBool*> (&param) != nullptr)
    {
        if (t.equalsIgnoreCase ("on")  || t.equalsIgnoreCase ("true")  || t == "1") return 1.0f;
        if (t.equalsIgnoreCase ("off") || t.equalsIgnoreCase ("false") || t == "0") return 0.0f;
        return std::nullopt;
    }

    if (! t.containsOnly ("-+.0123456789eE"))
        return std::nullopt;
    return param.getNormalisableRange().snapToLegalValue (t.getFloatValue());
}

bool PresetManager::loadXml (const juce::XmlElement& xml, juce::StringArray* problems)
{
    if (! xml.hasTagName (rootTag))
    {
        if (problems != nullptr) problems->add ("not an " + juce::String (rootTag));
        return false;
    }

    resetToDefaults();

    for (auto* e : xml.getChildWithTagNameIterator ("Param"))
    {
        const auto id = e->getStringAttribute ("id");
        auto* param = apvts.getParameter (id);
        if (param == nullptr)
        {
            if (problems != nullptr) problems->add ("unknown parameter " + id);
            continue;
        }
        const auto value = parseValue (*param, e->getStringAttribute ("value"));
        if (! value)
        {
            if (problems != nullptr) problems->add ("bad value for " + id + ": " + e->getStringAttribute ("value"));
            continue;
        }
        param->setValueNotifyingHost (param->convertTo0to1 (*value));
    }

    for (auto* e : xml.getChildWithTagNameIterator ("Macro"))
    {
        const int m = e->getIntAttribute ("index") - 1;
        if (juce::isPositiveAndBelow (m, numMacroNames))
            setMacroName (m, e->getStringAttribute ("name"));
        else if (problems != nullptr)
            problems->add ("bad macro index " + e->getStringAttribute ("index"));
    }

    for (auto* e : xml.getChildWithTagNameIterator ("Curve"))
    {
        const int s = e->getIntAttribute ("slot") - 1;
        if (juce::isPositiveAndBelow (s, numFxSlots))
            apvts.state.setProperty (ParamIDs::fxCurveProp (s), curveToString (curveFromString (e->getStringAttribute ("points"))), nullptr);
        else if (problems != nullptr)
            problems->add ("bad curve slot " + e->getStringAttribute ("slot"));
    }

    apvts.state.setProperty (presetNameProp, xml.getStringAttribute ("name", "Untitled"), nullptr);
    return true;
}

bool PresetManager::load (const juce::File& file, juce::StringArray* problems)
{
    if (auto xml = juce::XmlDocument::parse (file))
        return loadXml (*xml, problems);
    if (problems != nullptr) problems->add ("could not parse " + file.getFullPathName());
    return false;
}

std::unique_ptr<juce::XmlElement> PresetManager::createXml (const juce::String& name, const juce::String& category) const
{
    auto xml = std::make_unique<juce::XmlElement> (rootTag);
    xml->setAttribute ("name", name);
    xml->setAttribute ("category", category);
    xml->setAttribute ("version", 1);

    for (int m = 0; m < numMacroNames; ++m)
        if (const auto n = getMacroName (m); n != defaultMacroName (m))
        {
            auto* e = xml->createNewChildElement ("Macro");
            e->setAttribute ("index", m + 1);
            e->setAttribute ("name", n);
        }

    for (int s = 0; s < numFxSlots; ++s)
        if (const auto pts = apvts.state.getProperty (ParamIDs::fxCurveProp (s)).toString(); pts.isNotEmpty())
        {
            auto* e = xml->createNewChildElement ("Curve");
            e->setAttribute ("slot", s + 1);
            e->setAttribute ("points", pts);
        }

    for (auto* p : apvts.processor.getParameters())
    {
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (param == nullptr || std::abs (param->getValue() - param->getDefaultValue()) < 1.0e-6f)
            continue;

        const float plain = param->convertFrom0to1 (param->getValue());
        juce::String text;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
            text = choice->getCurrentChoiceName();
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
            text = plain > 0.5f ? "on" : "off";
        else
            text = juce::String (plain, 4).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");

        auto* e = xml->createNewChildElement ("Param");
        e->setAttribute ("id", param->getParameterID());
        e->setAttribute ("value", text);
    }
    return xml;
}

bool PresetManager::save (const juce::File& file, const juce::String& name, const juce::String& category)
{
    file.getParentDirectory().createDirectory();
    if (! createXml (name, category)->writeTo (file))
        return false;
    apvts.state.setProperty (presetNameProp, name, nullptr);
    return true;
}

juce::String PresetManager::getMacroName (int m) const
{
    const auto n = apvts.state.getProperty (macroNameProp (m)).toString();
    return n.isEmpty() ? defaultMacroName (m) : n;
}

void PresetManager::setMacroName (int m, const juce::String& name)
{
    const auto n = name.trim();
    if (n.isEmpty() || n == defaultMacroName (m))
        apvts.state.removeProperty (macroNameProp (m), nullptr);
    else
        apvts.state.setProperty (macroNameProp (m), n, nullptr);
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty (presetNameProp, "Init").toString();
}

} // namespace aptum
