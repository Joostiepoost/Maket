// Keys.h — between the keys of the toolkit and the keys of Model/Bindings
// (stage 4a).
//
// Model/Bindings keeps a key by its name, without interface code; here a
// name becomes a juce::KeyPress and back, and the added keys of a mouse
// event become the sum Model/Bindings counts with.

#pragma once

#include <JuceHeader.h>

#include "../Model/Bindings.h"

namespace keys
{

/** The added keys that are held, as Model/Bindings sums them. Away from the Mac the control key IS the
    command key, so there it counts as the command key alone. */
inline int addedKeys (const juce::ModifierKeys& mods)
{
    int sum = (mods.isCommandDown() ? maket::modCommand : 0) | (mods.isAltDown() ? maket::modOption : 0) | (mods.isShiftDown() ? maket::modShift : 0);
   #if JUCE_MAC
    if (mods.isCtrlDown()) sum |= maket::modControl;
   #endif
    return sum;
}

inline juce::ModifierKeys modifiersOf (int mods)
{
    int flags = 0;
    if (mods & maket::modCommand)   flags |= juce::ModifierKeys::commandModifier;
    if (mods & maket::modOption)    flags |= juce::ModifierKeys::altModifier;
    if (mods & maket::modShift)     flags |= juce::ModifierKeys::shiftModifier;
   #if JUCE_MAC
    if (mods & maket::modControl)   flags |= juce::ModifierKeys::ctrlModifier;
   #endif
    return juce::ModifierKeys (flags);
}

/** The key press a chord stands for; an invalid one when the chord has no key. */
inline juce::KeyPress pressOf (const maket::KeyChord& chord)
{
    if (chord.key.isEmpty()) return {};
    int code = 0;
    if (chord.key == "space")           code = juce::KeyPress::spaceKey;
    else if (chord.key == "return")     code = juce::KeyPress::returnKey;
    else if (chord.key == "escape")     code = juce::KeyPress::escapeKey;
    else if (chord.key == "tab")        code = juce::KeyPress::tabKey;
    else if (chord.key == "delete")     code = juce::KeyPress::deleteKey;
    else if (chord.key == "backspace")  code = juce::KeyPress::backspaceKey;
    else if (chord.key == "left")       code = juce::KeyPress::leftKey;
    else if (chord.key == "right")      code = juce::KeyPress::rightKey;
    else if (chord.key == "up")         code = juce::KeyPress::upKey;
    else if (chord.key == "down")       code = juce::KeyPress::downKey;
    else                                code = (int) juce::CharacterFunctions::toLowerCase (chord.key[0]);
    return juce::KeyPress (code, modifiersOf (chord.mods), 0);
}

/** The chord of a key press; an empty one for a press that is no key of its own (an added key alone). */
inline maket::KeyChord chordOf (const juce::KeyPress& press)
{
    maket::KeyChord chord;
    const int code = press.getKeyCode();
    if (code == juce::KeyPress::spaceKey)           chord.key = "space";
    else if (code == juce::KeyPress::returnKey)     chord.key = "return";
    else if (code == juce::KeyPress::escapeKey)     chord.key = "escape";
    else if (code == juce::KeyPress::tabKey)        chord.key = "tab";
    else if (code == juce::KeyPress::deleteKey)     chord.key = "delete";
    else if (code == juce::KeyPress::backspaceKey)  chord.key = "backspace";
    else if (code == juce::KeyPress::leftKey)       chord.key = "left";
    else if (code == juce::KeyPress::rightKey)      chord.key = "right";
    else if (code == juce::KeyPress::upKey)         chord.key = "up";
    else if (code == juce::KeyPress::downKey)       chord.key = "down";
    else if (code > 32 && code < 0x10000 && juce::CharacterFunctions::isPrintable ((juce::juce_wchar) code))
        chord.key = juce::String::charToString ((juce::juce_wchar) code).toUpperCase();
    else return chord;
    chord.mods = addedKeys (press.getModifiers());
    return chord;
}

/** True when the press is the key of that command. The two delete keys count as one. */
inline bool is (const maket::Bindings& bindings, const char* id, const juce::KeyPress& press)
{
    const auto bound = bindings.get (id);
    if (bound.key.isEmpty()) return false;
    auto pressed = chordOf (press);
    if (pressed.key == "delete" && bound.key == "backspace") pressed.key = "backspace";
    return pressed == bound;
}

/** A mouse gesture's added keys as they stand (`bindings` may be null: then the default). */
inline int mouseKeys (const maket::Bindings* bindings, const char* id)
{
    if (bindings != nullptr) return bindings->mouseMods (id);
    const auto* info = maket::Bindings::find (id);
    return info != nullptr ? maket::KeyChord::fromText (info->defaultValue).mods : 0;
}

/** True when exactly the gesture's added keys are held. */
inline bool mouseIs (const maket::Bindings* bindings, const char* id, const juce::ModifierKeys& mods)
{
    return mouseKeys (bindings, id) == addedKeys (mods);
}

/** True when the gesture's added keys are all held (others may be held too): for a key that changes a drag
    under way, such as "snapping the other way round". */
inline bool mouseHolds (const maket::Bindings* bindings, const char* id, const juce::ModifierKeys& mods)
{
    const int wanted = mouseKeys (bindings, id);
    return wanted != 0 && (addedKeys (mods) & wanted) == wanted;
}

/** A mouse gesture's added keys as signs, for a tooltip. */
inline juce::String mouseSigns (const maket::Bindings* bindings, const char* id)
{
    maket::KeyChord chord;
    chord.mods = mouseKeys (bindings, id);
    return chord.toDisplay();
}

/** A command's key as signs (`bindings` may be null: then the default); empty when it has none. */
inline juce::String signs (const maket::Bindings* bindings, const char* id)
{
    if (bindings != nullptr) return bindings->get (id).toDisplay();
    const auto* info = maket::Bindings::find (id);
    return info != nullptr ? maket::KeyChord::fromText (info->defaultValue).toDisplay() : juce::String();
}

/** A command's key in brackets for a tooltip, "  (⌘I)", or nothing when it has no key. */
inline juce::String hint (const maket::Bindings& bindings, const char* id)
{
    const auto bound = bindings.get (id);
    return bound.isEmpty() ? juce::String() : "  (" + bound.toDisplay() + ")";
}

} // namespace keys
