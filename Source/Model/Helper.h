// Helper.h — stage 18a: the helper that writes scripts from a description
// (the proposal "a local language model as script helper", Joost's words on
// its points H1 to H14 of Dec 2026).
//
// Maket leads: it tells the model what a script is and what it can call
// ("the card", made of Maket's own tables, so it is never behind), what is
// selected, and what is asked. It takes the script out of the answer, tries
// it on a copy of the roll with the machinery of stage 9f.2, and hands an
// error back with its line, a few times at most. Only a script that passed is
// given on. Nothing here changes a roll.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <functional>
#include <utility>
#include <vector>

#include "HelperServer.h"
#include "Script.h"

namespace maket::helper
{

using NamedTexts = std::vector<std::pair<juce::String, juce::String>>;      // name and text

/** What the helper works on: a copy of what a run of a script would get. */
struct Ground
{
    script::Session session;            // its reading frozen
    NamedTexts libraries;               // as a script gets them
    NamedTexts scripts;                 // the saved scripts, to take examples from (empty: none may be used)
    juce::int64 seed = 1;
    double limitSeconds = 20.0;         // for one trial
    bool asNew = false;                 // "As a new snippet" is ticked
    bool showNotes = true;              // the first selected notes are told
};

/** What is asked. */
struct Request
{
    juce::String words;
    juce::String script;                // the script in the editor, when that is to be changed ("" for a new one)
    juce::String mustOffer;             // a library function that is told of in any case
    int tries = 3;
    double seconds = 180.0;             // for all of it
};

/** One script that was tried. */
struct Attempt
{
    juce::String script;
    bool passed = false;
    juce::String outcome;               // "12 notes changed", or what went wrong
    int line = 0;                       // the line an error names
};

struct Result
{
    bool ok = false;                    // `script` passed its trial
    bool stopped = false;
    juce::String plan;                  // what the model says it understood
    juce::String script;
    juce::String words;                 // an answer in words, with no script (to a question on the script in the editor)
    juce::String outcome;               // how the trial went
    juce::String problem;               // why there is no script
    juce::String remark;                // something to look at in the model server
    std::vector<Attempt> attempts;
    double seconds = 0.0;
    int requestSigns = 0;               // how long the first request was
};

// --- What the model is told ---------------------------------------------------------------------

/** The part that is the same for every request: the rules, the functions, the Edition commands, two examples. */
const juce::String& card();
/** What is particular to one request: the snippet, functions of the libraries and scripts that are near to it, the
    script in the editor, and the request itself. */
juce::String requestText (const Ground&, const Request&);
/** The open snippet and what is selected in it, in words. */
juce::String situation (const Ground&);

/** The functions of the libraries that share words with the request, the nearest first. */
struct Offered { juce::String call, help, example, library; };
std::vector<Offered> functionsNear (const NamedTexts& libraries, const NamedTexts& scripts, const juce::String& words, int most = 18);
/** The functions of the libraries that a script calls. */
std::vector<Offered> functionsCalled (const NamedTexts& libraries, const juce::String& script);
/** The scripts that share words with the request, the nearest first (short ones only). */
NamedTexts scriptsNear (const NamedTexts& scripts, const juce::String& words, int most = 2);

/** "Copy for a chat": the card, the snippet and the script as one text, to paste into any assistant. The selected
    notes themselves are not in it: it is made to leave this Mac. */
juce::String textForChat (const Ground*, const juce::String& script);

// --- What the model answers ---------------------------------------------------------------------

struct Taken { juce::String plan, script, words; };
/** The line of plan and the script in an answer; what the model thought aloud before it is left out. */
Taken takeScript (const juce::String& answer);

/** Runs a script on a copy of the ground and tells how it went. */
Attempt tryOut (const Ground&, const juce::String& script, script::Engine&, script::Run* ran = nullptr, script::Product* product = nullptr);

/** What the helper tells while it works. */
struct Told { enum Kind { step, waiting } kind = step; juce::String text; };

/** Asks, tries, and hands errors back. It comes back when it is done; stop() may be called from another thread. */
class Helper
{
public:
    explicit Helper (Model& modelToAsk) : model (modelToAsk) {}
    Result run (const Ground&, const Request&);
    void stop()                         { stopAsked = true; engine.stop(); }
    /** Called on the thread run() is on. */
    std::function<void (const Told&)> onTold;

private:
    void tell (const juce::String& text, Told::Kind kind = Told::step)      { if (onTold) onTold ({ kind, text }); }
    Model& model;
    script::Engine engine;
    std::atomic<bool> stopAsked { false };
};

} // namespace maket::helper
