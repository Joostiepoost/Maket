// ProportionStripView.cpp — see ProportionStripView.h.

#include "ProportionStripView.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>

const juce::Colour ProportionStripView::seriesColour (0xff14806f);
const juce::Colour ProportionStripView::markColour (0xffb4501f);

namespace
{
    const juce::Colour paper (0xfffaf9f5), paperAlt (0xfff4f2ec), ink (0xff26262b);
    namespace prop = maket::proportion;

    juce::String shortTime (double ms)
    {
        const double seconds = ms / 1000.0;
        const int minutes = (int) (seconds / 60.0);
        return juce::String (minutes) + "'" + juce::String (seconds - minutes * 60.0, 1).paddedLeft ('0', 4) + "\"";
    }

    /** To the millisecond: 1'02.345". */
    juce::String preciseTime (double ms)
    {
        const auto whole = (juce::int64) std::llround (juce::jmax (0.0, ms));
        return juce::String (whole / 60000) + "'" + juce::String ((whole / 1000) % 60).paddedLeft ('0', 2) + "." + juce::String (whole % 1000).paddedLeft ('0', 3) + "\"";
    }

    // The geometric series the strip's menu offers (as Projet's).
    struct GeometricPreset { const char* factor; const char* until; const char* label; };
    const GeometricPreset geometricPresets[] = {
        { "2", "16", "\xc3\x97 2, up to 16 (1, 2, 4, 8 of 16)" },
        { "2", "32", "\xc3\x97 2, up to 32" },
        { "2", "64", "\xc3\x97 2, up to 64" },
        { "2", "128", "\xc3\x97 2, up to 128" },
        { "3", "81", "\xc3\x97 3, up to 81 (1, 3, 9, 27 of 81)" },
        { "1.5", "16", "\xc3\x97 1.5, up to 16" },
        { "phi", "phi^5", "\xc3\x97 \xcf\x86, up to \xcf\x86\xe2\x81\xb5" },
        { "phi", "phi^8", "\xc3\x97 \xcf\x86, up to \xcf\x86\xe2\x81\xb8" },
    };
    constexpr int numGeometricPresets = (int) (sizeof (geometricPresets) / sizeof (geometricPresets[0]));
    const juce::String dash = juce::String::fromUTF8 (" \xe2\x80\x93 ");
}

ProportionStripView::ProportionStripView()
{
    setOpaque (true);
}

double ProportionStripView::pixelsPerMs() const
{
    return xOf ? juce::jmax (1.0e-9, (xOf (1000.0) - xOf (0.0)) / 1000.0) : 0.1;
}

double ProportionStripView::reachMs() const        { return 8.0 / pixelsPerMs(); }
juce::String ProportionStripView::timeText (double ms)     { return preciseTime (ms); }

const std::vector<prop::Tick>& ProportionStripView::ticks() const
{
    const auto* s = current();
    const auto f = currentFrame();
    if (s == nullptr || ! f.isValid()) { tickCache.clear(); tickCacheKey.clear(); return tickCache; }
    const double width = f.length * pixelsPerMs();
    const auto key = prop::formatList (s->denominators) + "|" + s->series + "|" + juce::String ((int) s->finer) + "|" + juce::String (width, 3);
    if (key != tickCacheKey)
    {
        tickCache = prop::ticks (s->denominators, s->series, width, s->finer);
        tickCacheKey = key;
    }
    return tickCache;
}

void ProportionStripView::refresh()        { repaint(); }

void ProportionStripView::setReadout (const juce::String& text, double ms)
{
    if (text == readout && std::abs (ms - readoutMs) < 1.0e-9) return;
    readout = text;
    readoutMs = ms;
    repaint();
}

juce::String ProportionStripView::readoutFor (const juce::String& edge, double ms) const
{
    const auto* s = current();
    const auto f = currentFrame();
    if (s == nullptr || ! f.isValid()) return edge + "  " + preciseTime (ms);
    return prop::readout (edge, f.proportionOf (ms), nameOf (f), preciseTime (ms), s->denominators);
}

juce::String ProportionStripView::describeStretch (double startMs, double endMs) const
{
    const auto* s = current();
    const auto f = currentFrame();
    if (s == nullptr || ! f.isValid()) return {};
    if (endMs <= f.start + 1.0e-6) return "before it";
    if (startMs >= f.end() - 1.0e-6) return "after it";
    if (std::abs (startMs - f.start) < 1.0e-6 && std::abs (endMs - f.end()) < 1.0e-6) return "all of it: from its start to its end";
    return "from " + prop::describe (f.proportionOf (startMs), s->denominators) + " to " + prop::describe (f.proportionOf (endMs), s->denominators)
           + ", " + prop::describe ((endMs - startMs) / f.length, s->denominators) + " long";
}

std::vector<ProportionStripView::Through> ProportionStripView::throughLines() const
{
    std::vector<Through> out;
    const auto* s = current();
    const auto f = currentFrame();
    if (s == nullptr || ! s->shown || ! f.isValid()) return out;
    for (const auto& k : ticks())
        if (k.labelled) out.push_back ({ f.at (k.position), k.series ? Through::Kind::series : k.rank <= 3.0 ? Through::Kind::plain : Through::Kind::faint });
    if (f.key != words.wholeKey) { out.push_back ({ f.start, Through::Kind::frameEnd }); out.push_back ({ f.end(), Through::Kind::frameEnd }); }
    for (const auto* m : s->marksOf (f.key)) out.push_back ({ f.at (m->position), Through::Kind::mark });
    return out;
}

std::vector<double> ProportionStripView::catchHolds() const
{
    std::vector<double> out;
    const auto* s = current();
    const auto f = currentFrame();
    if (s == nullptr || ! s->shown || ! s->snap || ! f.isValid()) return out;
    out.push_back (f.start);
    out.push_back (f.end());
    for (const auto* m : s->marksOf (f.key)) if (m->id != dragMark) out.push_back (f.at (m->position));
    return out;
}

std::vector<double> ProportionStripView::catchLines() const
{
    std::vector<double> out;
    const auto* s = current();
    const auto f = currentFrame();
    if (s == nullptr || ! s->shown || ! s->snap || ! f.isValid()) return out;
    for (const auto& k : ticks()) out.push_back (f.at (k.position));
    return out;
}

std::vector<double> ProportionStripView::allHolds (bool withFrame) const
{
    auto out = holds ? holds() : std::vector<double>();
    out.push_back (0.0);
    if (withFrame) for (double t : catchHolds()) out.push_back (t);
    return out;
}

double ProportionStripView::caught (double ms, bool withFrame, bool withLines) const
{
    const auto c = maket::catchTime (ms, allHolds (withFrame), withLines ? catchLines() : std::vector<double>(), reachMs());
    caughtAt = c.at;
    return ms + c.shift;
}

const maket::ProportionMark* ProportionStripView::markAt (juce::Point<int> at) const
{
    const auto* s = current();
    const auto f = currentFrame();
    if (s == nullptr || ! f.isValid() || at.x < left()) return nullptr;
    const maket::ProportionMark* best = nullptr;
    int nearest = 6;
    for (const auto* m : s->marksOf (f.key))
    {
        const int distance = std::abs (at.x - x (f.at (m->position)));
        if (distance < nearest) { nearest = distance; best = m; }
    }
    return best;
}

void ProportionStripView::edit (const juce::String& what, const std::function<void (maket::ProportionStrip&)>& change)
{
    const auto* s = current();
    if (s == nullptr || ! onChange) return;
    auto next = *s;
    change (next);
    onChange (next, true, what);
    repaint();
}

void ProportionStripView::ask (const juce::String& title, const juce::String& message, const juce::StringPairArray& fields,
                               std::function<juce::String (const juce::StringArray& typed)> take)
{
    auto* w = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon);
    const auto labels = fields.getAllKeys();
    for (int i = 0; i < labels.size(); ++i) w->addTextEditor ("f" + juce::String (i), fields[labels[i]], labels[i]);
    w->addButton ("Take over", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ProportionStripView> safe (this);
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    const int count = labels.size();
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, count, take] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        juce::StringArray typed;
        for (int i = 0; i < count; ++i) typed.add (window->getTextEditorContents ("f" + juce::String (i)));
        const auto problem = take (typed);
        if (problem.isNotEmpty()) safe->notice (problem, true);
        // The keys go back to what lies under the strip (the roll), so that undo answers at once.
        if (auto* under = safe->getParentComponent(); under != nullptr && under->isShowing()) under->grabKeyboardFocus();
    }), true);
    if (auto* field = w->getTextEditor ("f0")) { field->grabKeyboardFocus(); field->selectAll(); }      // ready to type over
}

void ProportionStripView::newMarkAtPlayhead()
{
    const auto* s = current();
    if (s == nullptr) return;
    const auto f = currentFrame();
    const double at = f.proportionOf (playhead ? playhead() : 0.0);
    if (! f.isValid() || at < 0.0 || at > 1.0)
    {
        notice ("The playhead lies outside " + nameOf (f) + ", which the strip measures: a mark lies inside its frame.", true);
        return;
    }
    newMarkAt (at);
}

void ProportionStripView::newMarkAt (double position)
{
    const auto* s = current();
    if (s == nullptr) return;
    const auto f = currentFrame();
    juce::StringPairArray fields;
    fields.set ("Name", s->freeMarkName (f.key, "m"));
    ask ("New mark", "At " + prop::describe (position, s->denominators) + " of " + nameOf (f) + " (" + preciseTime (f.at (position)) + "). It follows its frame.",
         fields, [this, position, key = f.key] (const juce::StringArray& typed) -> juce::String
    {
        const auto* now = current();
        if (now == nullptr) return {};
        auto next = *now;
        if (next.addMark (key, typed[0], position) == nullptr)
            return "No mark was made: a mark's name begins with a letter, has letters, digits and _ only, and is not yet a mark of this frame "
                   "(phi, golden, pi, sqrt and of are taken).";
        next.shown = true;
        const auto made = next.marks.back().name;
        if (onChange) onChange (next, true, "New mark " + made);
        notice ("mark " + made + " at " + prop::describe (position, next.denominators) + " of " + nameOf (currentFrame()));
        repaint();
        return {};
    });
}

void ProportionStripView::showMarkMenu (const juce::String& markId)
{
    const auto* s = current();
    const auto* mark = s != nullptr ? s->findMark (markId) : nullptr;
    if (mark == nullptr) return;
    const auto f = currentFrame();
    const auto name = mark->name, expression = mark->expression;
    const double head = playhead ? playhead() : 0.0;
    juce::PopupMenu m;
    m.addSectionHeader (name + " = " + prop::describe (mark->position, s->denominators) + " of " + nameOf (f) + "   " + preciseTime (f.at (mark->position)));
    m.addItem (1, "Rename...");
    m.addItem (2, "Type its proportion...");
    m.addItem (3, "Move it to the playhead", f.isValid() && f.proportionOf (head) >= 0.0 && f.proportionOf (head) <= 1.0);
    m.addItem (4, "Put the playhead on it");
    m.addSeparator();
    m.addItem (5, "Remove the mark");
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<ProportionStripView> (this), markId, name, expression] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        auto& view = *safe;
        if (picked == 1)
        {
            juce::StringPairArray fields;
            fields.set ("Name", name);
            view.ask ("Rename the mark " + name, "Marks that name it in their proportion follow the new name.", fields,
                      [safe, markId, name] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr || safe->current() == nullptr) return {};
                auto next = *safe->current();
                const auto r = next.renameMark (markId, typed[0]);
                if (r.failed()) return r.getErrorMessage();
                if (safe->onChange) safe->onChange (next, true, "Rename the mark " + name);
                safe->repaint();
                return {};
            });
        }
        else if (picked == 2)
        {
            juce::StringPairArray fields;
            fields.set ("Proportion", expression);
            view.ask ("The proportion of " + name,
                      juce::String::fromUTF8 ("Of its frame, from 0 to 1: 3/11, 0.2727, 27.3%, 3:8, golden, 1/phi, 2/3 of 3/4, or with another mark of this frame: a1 + 1/12."),
                      fields, [safe, markId, name] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr || safe->current() == nullptr) return {};
                auto next = *safe->current();
                const auto r = next.setMark (markId, typed[0]);
                if (r.failed()) return r.getErrorMessage();
                if (safe->onChange) safe->onChange (next, true, "The proportion of the mark " + name);
                safe->repaint();
                return {};
            });
        }
        else if (picked == 3)
        {
            const double at = view.currentFrame().proportionOf (view.playhead ? view.playhead() : 0.0);
            view.edit ("Move the mark " + name, [&] (maket::ProportionStrip& next) { next.moveMark (markId, at); });
        }
        else if (picked == 4)
        {
            if (const auto* now = view.current())
                if (const auto* k = now->findMark (markId))
                    if (view.onPlayheadSet) view.onPlayheadSet (view.currentFrame().at (k->position));
        }
        else if (picked == 5) view.edit ("Remove the mark " + name, [&] (maket::ProportionStrip& next) { next.removeMark (markId); });
    });
}

void ProportionStripView::showMenu()
{
    const auto* current = this->current();
    if (current == nullptr) return;
    const auto& strip = *current;
    const auto f = currentFrame();
    const auto series = strip.series;
    const auto& dens = strip.denominators;

    juce::PopupMenu frameMenu;
    const auto choices = frameChoices ? frameChoices() : std::vector<FrameChoice>();
    for (size_t i = 0; i < choices.size(); ++i)
        if (! choices[i].afterSpan) frameMenu.addItem (100 + (int) i, choices[i].text, choices[i].enabled, choices[i].ticked);
    frameMenu.addItem (11, strip.hasSpan() ? "The span (" + preciseTime (strip.spanStart) + dash + preciseTime (strip.spanEnd) + ")"
                                           : juce::String ("A span: drag on the strip"), strip.hasSpan(), f.key == "span");
    for (size_t i = 0; i < choices.size(); ++i)
        if (choices[i].afterSpan) frameMenu.addItem (100 + (int) i, choices[i].text, choices[i].enabled, choices[i].ticked);

    juce::PopupMenu divisions;
    for (int d = 2; d <= 20; ++d) divisions.addItem (200 + d, "1/" + juce::String (d), true, prop::indexOf (dens, (double) d) >= 0);
    divisions.addSeparator();
    bool anyOwn = false;
    for (auto d : dens)
        if (std::abs (d - std::round (d)) > 1.0e-9 || d > 20.0)
        {
            if (! anyOwn) divisions.addSectionHeader ("Your own (click to remove)");
            anyOwn = true;
            divisions.addItem (400 + prop::indexOf (dens, d), "1/" + prop::formatNumber (d), true, true);
        }
    divisions.addItem (20, "Add your own denominator (for example 7.5)...");
    divisions.addSeparator();
    divisions.addItem (21, "Halves to sixths, and eighths");
    divisions.addItem (22, "Up to twelfths");
    divisions.addItem (23, "Every denominator up to 20");
    divisions.addItem (24, "Prime denominators up to 19");
    divisions.addItem (25, "None");

    const int golden = prop::seriesPart (series, "golden").getIntValue();
    const int fib = prop::seriesPart (series, "fibonacci").getIntValue();
    const int harmonic = prop::seriesPart (series, "harmonic").getIntValue();
    const int primes = prop::seriesPart (series, "primes").getIntValue();
    const auto geometric = prop::seriesPart (series, "geometric");
    const auto geometricTo = prop::seriesPart (series, "geometric.to");
    const auto geometricFrom = prop::seriesPart (series, "geometric.from");
    const auto ownSeries = prop::seriesPart (series, "custom");
    juce::PopupMenu seriesMenu;
    auto direction = [&] (juce::PopupMenu& into, const juce::String& key, int base, bool on)
    {
        const auto dir = prop::seriesPart (series, key + ".dir");
        juce::PopupMenu d;
        d.addItem (base, "From the start", true, dir != "reversed" && dir != "both");
        d.addItem (base + 1, "From the end (reversed)", true, dir == "reversed");
        d.addItem (base + 2, "Both", true, dir == "both");
        into.addSeparator();
        into.addSubMenu ("Direction", d, on);
    };
    auto title = [] (const juce::String& name, const juce::String& chosenPart) { return chosenPart.isEmpty() ? name : name + ": " + chosenPart; };

    juce::PopupMenu goldenMenu;
    goldenMenu.addItem (500, "Off", true, golden == 0);
    for (int level = 1; level <= 3; ++level)
        goldenMenu.addItem (500 + level, juce::String (level) + (level == 1 ? " level (0.382, 0.618)" : " levels"), true, golden == level);
    seriesMenu.addSubMenu (title ("Golden section", golden > 0 ? juce::String (golden) + (golden == 1 ? " level" : " levels") : juce::String()), goldenMenu, true, juce::Image(), golden > 0);

    juce::PopupMenu fibMenu;
    fibMenu.addItem (510, "Off", true, fib == 0);
    for (int n : { 5, 8, 13, 21, 34, 55 }) fibMenu.addItem (510 + n, "Parts of " + juce::String (n), true, fib == n);
    direction (fibMenu, "fibonacci", 700, fib > 0);
    seriesMenu.addSubMenu (title ("Fibonacci", fib > 0 ? "parts of " + juce::String (fib) : juce::String()), fibMenu, true, juce::Image(), fib > 0);

    juce::PopupMenu harmonicMenu;
    harmonicMenu.addItem (600, "Off", true, harmonic == 0);
    for (int n : { 4, 6, 8, 12, 16, 24, 32, 64 }) harmonicMenu.addItem (600 + n, "Up to 1/" + juce::String (n), true, harmonic == n);
    direction (harmonicMenu, "harmonic", 710, harmonic > 0);
    seriesMenu.addSubMenu (title ("Harmonic (1/2, 1/3 ...)", harmonic > 0 ? "up to 1/" + juce::String (harmonic) : juce::String()), harmonicMenu, true, juce::Image(), harmonic > 0);

    juce::PopupMenu primesMenu;
    primesMenu.addItem (1100, "Off", true, primes == 0);
    bool listed = primes == 0;
    for (int n : { 7, 11, 13, 17, 19, 23, 29, 31, 37, 43, 53 })
    {
        primesMenu.addItem (1100 + n, "Up to " + juce::String (n) + " (in " + juce::String (n) + " parts)", true, primes == n);
        listed = listed || primes == n;
    }
    if (! listed) primesMenu.addItem (1100 + juce::jlimit (0, 199, primes), "Up to " + juce::String (primes) + " (in " + juce::String (primes) + " parts)", true, true);
    primesMenu.addItem (30, "Another value...");
    direction (primesMenu, "primes", 720, primes > 0);
    seriesMenu.addSubMenu (title ("Primes (2, 3, 5, 7 ...)", primes > 0 ? "up to " + juce::String (primes) : juce::String()), primesMenu, true, juce::Image(), primes > 0);

    juce::PopupMenu geometricMenu;
    geometricMenu.addItem (1300, "Off", true, geometric.isEmpty());
    listed = geometric.isEmpty();
    for (int i = 0; i < numGeometricPresets; ++i)
    {
        const auto& g = geometricPresets[i];
        const bool on = geometric == g.factor && geometricTo == g.until && (geometricFrom.isEmpty() || geometricFrom == "1");
        geometricMenu.addItem (1301 + i, juce::String::fromUTF8 (g.label), true, on);
        listed = listed || on;
    }
    const auto own = juce::String::fromUTF8 ("\xc3\x97 ") + geometric + ", up to " + (geometricTo.isEmpty() ? juce::String ("64") : geometricTo)
                     + (geometricFrom.isEmpty() ? juce::String() : ", from " + geometricFrom);
    if (! listed) geometricMenu.addItem (31, "Yours: " + own, true, true);
    geometricMenu.addItem (31, "Your own start, factor and end...");
    direction (geometricMenu, "geometric", 730, geometric.isNotEmpty());
    seriesMenu.addSubMenu (title ("Geometric (1, then times a factor)", geometric.isNotEmpty() ? own : juce::String()), geometricMenu, true, juce::Image(), geometric.isNotEmpty());

    juce::PopupMenu ownMenu;
    ownMenu.addItem (32, ownSeries.isNotEmpty() ? "Change it (" + ownSeries + ")..." : juce::String ("Type it..."));
    ownMenu.addItem (33, "Off", ownSeries.isNotEmpty());
    direction (ownMenu, "custom", 740, ownSeries.isNotEmpty());
    seriesMenu.addSubMenu (title ("Your own", ownSeries), ownMenu, true, juce::Image(), ownSeries.isNotEmpty());
    seriesMenu.addSeparator();
    seriesMenu.addItem (34, "All series off", series.isNotEmpty());

    juce::PopupMenu m;
    m.addSectionHeader ("Proportion strip");
    m.addSubMenu ("Frame: " + nameOf (f), frameMenu);
    m.addItem (13, words.setLength);
    m.addItem (14, words.reachLength, strip.surfaceLength > 0.0);
    m.addItem (15, "Remove the span", strip.hasSpan());
    m.addSeparator();
    m.addSubMenu ("Divisions", divisions);
    m.addItem (16, "Finer divisions appear as you zoom in", true, strip.finer);
    m.addSubMenu ("Series", seriesMenu);
    m.addItem (17, words.catchItem, true, strip.snap);
    m.addSeparator();
    m.addItem (18, "New mark at the playhead");
    m.addItem (19, "Split the frame by a ratio into marks...", f.isValid());
    m.addItem (26, "Remove the marks of this frame", ! strip.marksOf (f.key).empty());
    m.addSeparator();
    m.addItem (27, "Hide the strip");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (0, 0, juce::jmax (40, left()), getHeight()))),
                     [safe = juce::Component::SafePointer<ProportionStripView> (this), choices] (int r)
    {
        if (safe == nullptr || r == 0 || safe->current() == nullptr) return;
        auto& view = *safe;
        const auto now = *view.current();
        const auto key = view.currentFrame().key;
        using Strip = maket::ProportionStrip;
        const auto setSeries = [&view] (const juce::String& part, const juce::String& value)
        {
            view.edit ("The series of the proportion strip", [&] (Strip& s) { s.series = prop::withSeriesPart (s.series, part, value); });
        };
        const auto number = [] (int v) { return v > 0 ? juce::String (v) : juce::String(); };

        if (r >= 100 && r < 100 + (int) choices.size())
        {
            if (const auto& choice = choices[(size_t) (r - 100)]; choice.choose) view.edit ("The frame of the proportion strip", choice.choose);
        }
        else if (r == 11) view.edit ("The frame of the proportion strip", [] (Strip& s) { s.frame = "span"; });
        else if (r == 13)
        {
            juce::StringPairArray fields;
            fields.set ("Length", now.surfaceLength > 0.0 ? preciseTime (now.surfaceLength) : juce::String());
            view.ask (view.words.lengthTitle, view.words.lengthText, fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                const auto text = typed[0].trim();
                const double ms = text.isEmpty() ? 0.0 : maket::timeFromText (text);
                if (ms < 0.0 || (text.isNotEmpty() && ms < Strip::shortest)) return "That is not a length: type 12'00\", 12:00 or a number of seconds.";
                safe->edit ("The length the strip measures", [ms] (Strip& s) { s.surfaceLength = ms; });
                return {};
            });
        }
        else if (r == 14) view.edit ("The length the strip measures", [] (Strip& s) { s.surfaceLength = 0.0; });
        else if (r == 15) view.edit ("Remove the span", [&view] (Strip& s) { s.spanStart = s.spanEnd = 0.0; if (s.frame == "span") s.frame = view.words.wholeKey; });
        else if (r == 16) view.edit ("Finer divisions", [] (Strip& s) { s.finer = ! s.finer; });
        else if (r == 17) view.edit ("Catching on the strip", [] (Strip& s) { s.snap = ! s.snap; });
        else if (r == 18) view.newMarkAtPlayhead();
        else if (r == 19)
        {
            juce::StringPairArray fields;
            fields.set ("Ratio", "2:3:5:8");
            fields.set ("Names begin with", "r");
            view.ask ("Split the frame by a ratio into marks", "The parts, with colons between them: 2:3:5:8 gives marks at 1/9, 5/18 and 5/9; 1:1:1 at 1/3 and 2/3.",
                      fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr || safe->current() == nullptr) return {};
                auto next = *safe->current();
                const auto inFrame = safe->currentFrame();
                const int made = next.splitIntoMarks (inFrame.key, typed[0], typed[1]);
                if (made == 0) return "That is not a ratio: type parts with colons between them, as 2:3:5:8.";
                if (safe->onChange) safe->onChange (next, true, "Split the frame into marks");
                safe->notice (juce::String (made) + (made == 1 ? " mark made" : " marks made") + " in " + safe->nameOf (inFrame));
                safe->repaint();
                return {};
            });
        }
        else if (r == 20)
        {
            juce::StringPairArray fields;
            fields.set ("Denominator", "7.5");
            view.ask ("Your own denominator", "A number above 1, also with decimals: 7.5 gives seven whole parts and a half part at the end.",
                      fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                const auto value = prop::parse (typed[0]);
                if (! value.ok) return value.error;
                if (value.value <= 1.0 || value.value > 1000.0) return "A denominator lies above 1, and at most at 1000.";
                safe->edit ("The divisions of the proportion strip", [&value] (Strip& s)
                {
                    if (prop::indexOf (s.denominators, value.value) < 0) s.denominators.add (value.value);
                    std::sort (s.denominators.begin(), s.denominators.end());
                });
                return {};
            });
        }
        else if (r >= 21 && r <= 25) view.edit ("The divisions of the proportion strip", [r] (Strip& s)
        {
            auto& list = s.denominators;
            list.clear();
            if (r == 21) for (double d : { 2.0, 3.0, 4.0, 5.0, 6.0, 8.0 }) list.add (d);
            if (r == 22) list = prop::denominatorsUpTo (12);
            if (r == 23) list = prop::denominatorsUpTo (20);
            if (r == 24) for (double d : { 2.0, 3.0, 5.0, 7.0, 11.0, 13.0, 17.0, 19.0 }) list.add (d);
        });
        else if (r == 26) view.edit ("Remove the marks of the frame", [&key] (Strip& s) { s.removeMarksOf (key); });
        else if (r == 27) view.edit ("Hide the proportion strip", [] (Strip& s) { s.shown = false; });
        else if (r == 30)
        {
            juce::StringPairArray fields;
            fields.set ("In how many parts", number (prop::seriesPart (now.series, "primes").getIntValue()));
            view.ask ("Primes", "The frame in N parts, with a point at each prime below N. N from 3 to 1000.", fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                const int n = typed[0].trim().getIntValue();
                if (n < 3 || n > 1000) return "Type a whole number from 3 to 1000.";
                safe->edit ("The series of the proportion strip", [n] (Strip& s) { s.series = prop::withSeriesPart (s.series, "primes", juce::String (n)); });
                return {};
            });
        }
        else if (r == 31)
        {
            juce::StringPairArray fields;
            fields.set ("Start", prop::seriesPart (now.series, "geometric.from").isEmpty() ? juce::String ("1") : prop::seriesPart (now.series, "geometric.from"));
            fields.set ("Factor", prop::seriesPart (now.series, "geometric").isEmpty() ? juce::String ("2") : prop::seriesPart (now.series, "geometric"));
            fields.set ("Up to (the frame's end)", prop::seriesPart (now.series, "geometric.to").isEmpty() ? juce::String ("64") : prop::seriesPart (now.series, "geometric.to"));
            view.ask ("A geometric series", "From the start, each term the one before times the factor, up to the end value, which is the frame's end. "
                      "Numbers or expressions: 1.5, phi, sqrt(2), phi^5.", fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr || safe->current() == nullptr) return {};
                auto spec = safe->current()->series;
                spec = prop::withSeriesPart (spec, "geometric", typed[1]);
                spec = prop::withSeriesPart (spec, "geometric.to", typed[2]);
                spec = prop::withSeriesPart (spec, "geometric.from", typed[0].trim() == "1" ? juce::String() : typed[0]);
                const auto worked = prop::geometricSeries (spec);
                if (! worked.ok) return worked.problem.isEmpty() ? juce::String ("Type a factor above 1.") : worked.problem;
                safe->edit ("The series of the proportion strip", [&spec] (Strip& s) { s.series = spec; });
                return {};
            });
        }
        else if (r == 32)
        {
            juce::StringPairArray fields;
            fields.set ("Proportions", prop::seriesPart (now.series, "custom"));
            view.ask ("Your own series", "Proportions of the frame with commas between them: 1/7, 3/7, golden of 1/2.", fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                for (const auto& part : juce::StringArray::fromTokens (typed[0], ",", ""))
                    if (part.trim().isNotEmpty())
                        if (const auto value = prop::parse (part); ! value.ok) return "\"" + part.trim() + "\": " + value.error;
                safe->edit ("The series of the proportion strip", [&typed] (Strip& s) { s.series = prop::withSeriesPart (s.series, "custom", typed[0]); });
                return {};
            });
        }
        else if (r == 33) setSeries ("custom", {});
        else if (r == 34) view.edit ("The series of the proportion strip", [] (Strip& s) { s.series.clear(); });
        else if (r >= 200 && r <= 220) view.edit ("The divisions of the proportion strip", [r] (Strip& s)
        {
            auto& list = s.denominators;
            const int at = prop::indexOf (list, (double) (r - 200));
            if (at >= 0) list.remove (at); else list.add ((double) (r - 200));
            std::sort (list.begin(), list.end());
        });
        else if (r >= 400 && r < 500) view.edit ("The divisions of the proportion strip", [r] (Strip& s) { if (r - 400 < s.denominators.size()) s.denominators.remove (r - 400); });
        else if (r >= 500 && r <= 503) setSeries ("golden", number (r - 500));
        else if (r >= 510 && r <= 565) setSeries ("fibonacci", number (r - 510));
        else if (r >= 600 && r <= 664) setSeries ("harmonic", number (r - 600));
        else if (r >= 700 && r <= 742)
        {
            const char* keys[] = { "fibonacci", "harmonic", "primes", "geometric", "custom" };
            const int which = (r - 700) / 10, dir = (r - 700) % 10;
            if (which >= 0 && which < 5 && dir <= 2)
                setSeries (juce::String (keys[which]) + ".dir", dir == 1 ? "reversed" : dir == 2 ? "both" : "");
        }
        else if (r >= 1100 && r < 1300) setSeries ("primes", number (r - 1100));
        else if (r >= 1300 && r <= 1300 + numGeometricPresets) view.edit ("The series of the proportion strip", [r] (Strip& s)
        {
            auto spec = s.series;
            const bool off = r == 1300;
            spec = prop::withSeriesPart (spec, "geometric", off ? juce::String() : juce::String (geometricPresets[r - 1301].factor));
            spec = prop::withSeriesPart (spec, "geometric.to", off ? juce::String() : juce::String (geometricPresets[r - 1301].until));
            spec = prop::withSeriesPart (spec, "geometric.from", {});
            if (off) spec = prop::withSeriesPart (spec, "geometric.dir", {});
            s.series = spec;
        });
    });
}

// --- Drawing --------------------------------------------------------------------------

void ProportionStripView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds();
    g.fillAll (paperAlt);
    g.setColour (ink.withAlpha (0.35f));
    g.fillRect (0, bounds.getBottom() - 1, bounds.getWidth(), 1);
    const auto* s = current();
    if (s == nullptr) return;
    const auto f = currentFrame();
    const int axis = left();

    // Its name, left of the time axis; a click opens the menu.
    if (axis > 30)
    {
        const juce::Rectangle<int> label (0, 0, axis, bounds.getHeight());
        g.setColour (look.labelBack);
        g.fillRect (label.withTrimmedBottom (look.labelUnderline ? 0 : 1));
        const auto font = Theme::font (look.labelFont);
        g.setFont (font);
        auto text = "Proportion: " + nameOf (f) + (f.isValid() ? "  " + shortTime (f.length) : juce::String());
        const int room = label.getWidth() - 2 * look.labelInset - 12;
        if (juce::GlyphArrangement::getStringWidthInt (font, text) > room) text = nameOf (f) + (f.isValid() ? "  " + shortTime (f.length) : juce::String());
        if (juce::GlyphArrangement::getStringWidthInt (font, text) > room) text = nameOf (f);
        g.setColour (look.labelText);
        g.drawText (text, label.reduced (look.labelInset, 0).withTrimmedRight (12), juce::Justification::centredLeft, true);
        juce::Path arrow;
        const float ax = (float) label.getRight() - 14.0f, ay = (float) label.getCentreY() - 2.0f;
        arrow.addTriangle (ax, ay, ax + 8.0f, ay, ax + 4.0f, ay + 5.0f);
        g.setColour (look.labelArrow);
        g.fillPath (arrow);
        g.setColour (look.labelLine);
        g.fillRect (axis - 1, 0, 1, bounds.getHeight() - (look.labelUnderline ? 0 : 1));
        if (look.labelUnderline) g.fillRect (0, bounds.getBottom() - 1, axis, 1);
    }

    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (bounds.withTrimmedLeft (axis));
    const auto strip = bounds.withTrimmedLeft (axis);
    if (! f.isValid())
    {
        g.setColour (ink.withAlpha (0.55f));
        g.setFont (Theme::font (11.0f));
        g.drawText (words.nothingYet, strip.reduced (8, 0), juce::Justification::centredLeft, true);
        if (paintOver) paintOver (g, strip);
        return;
    }
    const int x0 = x (f.start), x1 = x (f.end());
    // What lies outside the frame is a shade darker.
    g.setColour (ink.withAlpha (0.07f));
    if (x0 > strip.getX()) g.fillRect (strip.getX(), strip.getY(), x0 - strip.getX(), strip.getHeight() - 1);
    if (x1 < strip.getRight()) g.fillRect (x1, strip.getY(), strip.getRight() - x1, strip.getHeight() - 1);

    const auto clip = g.getClipBounds();
    struct Label { int x; juce::String text; double key; juce::Colour colour; };
    std::vector<Label> labels;
    for (const auto& k : ticks())
    {
        const int at = x (f.at (k.position));
        if (at < clip.getX() - 2 || at > clip.getRight() + 2) continue;
        const int height = juce::roundToInt ((float) (strip.getHeight() - 13) * k.height);
        g.setColour (k.series ? seriesColour : ink.withAlpha (k.rank <= 3.0 ? 0.9f : 0.5f));
        g.fillRect (at, strip.getBottom() - 1 - height, k.series ? 2 : 1, height);
        if (k.labelled) labels.push_back ({ at, k.label, k.series ? 3.5 : k.rank, k.series ? seriesColour : ink.withAlpha (k.rank <= 3.0 ? 0.95f : 0.7f) });
    }
    // The frame's two ends.
    g.setColour (ink);
    g.fillRect (x0, strip.getY() + 2, 2, strip.getHeight() - 3);
    g.fillRect (x1 - 1, strip.getY() + 2, 2, strip.getHeight() - 3);

    // Labels: the simplest fractions first, each only where there is room for it.
    std::stable_sort (labels.begin(), labels.end(), [] (const Label& a, const Label& b) { return a.key < b.key; });
    std::vector<juce::Range<int>> taken;
    const auto font = Theme::font (10.0f);
    const auto place = [&] (int at, const juce::String& text, juce::Colour colour, bool bold)
    {
        if (bold) g.setFont (Theme::font (10.5f, true)); else g.setFont (font);
        const int width = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 6;
        const juce::Range<int> wanted (at + 2, at + 2 + width);
        for (const auto& t : taken) if (t.intersects (wanted)) return;
        taken.push_back (wanted.expanded (3));
        g.setColour (colour);
        g.drawText (text, wanted.getStart() + 1, strip.getY() + 1, width, 12, juce::Justification::centredLeft, false);
    };
    // The marks: a line with a small flag and its name. Their names come before the fractions.
    for (const auto* m : s->marksOf (f.key))
    {
        const int at = x (f.at (m->position));
        if (at < clip.getX() - 120 || at > clip.getRight() + 2) continue;
        g.setColour (markColour);
        g.fillRect (at, strip.getY() + 1, 2, strip.getHeight() - 2);
        juce::Path flag;
        flag.addTriangle ((float) at + 2.0f, (float) strip.getY() + 1.0f, (float) at + 8.0f, (float) strip.getY() + 4.5f, (float) at + 2.0f, (float) strip.getY() + 8.0f);
        g.fillPath (flag);
        place (at + 7, m->name, markColour, true);
    }
    for (const auto& l : labels) place (l.x, l.text, l.colour, false);

    if (paintOver) paintOver (g, strip);

    // Where what is being moved lies in the frame.
    if (readout.isNotEmpty())
    {
        g.setFont (Theme::font (11.5f, true));
        const int width = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), readout) + 16;
        const int at = x (readoutMs);
        const int boxX = at + 10 + width <= strip.getRight() ? at + 10 : juce::jmax (strip.getX(), at - 10 - width);
        const juce::Rectangle<int> box (boxX, strip.getY() + 5, width, 20);
        g.setColour (ink.withAlpha (0.92f));
        g.fillRoundedRectangle (box.toFloat(), 4.0f);
        g.setColour (paper);
        g.drawText (readout, box, juce::Justification::centred, false);
    }
}

// --- The mouse ------------------------------------------------------------------------

void ProportionStripView::mouseMove (const juce::MouseEvent& e)
{
    const auto* s = current();
    const auto f = currentFrame();
    bool edge = false;
    if (s != nullptr && e.x >= left() && markAt (e.getPosition()) == nullptr && f.isValid())
    {
        const auto near = [&] (double ms) { return std::abs (e.x - x (ms)) <= 5; };
        edge = (f.key == "span" && (near (f.start) || near (f.end()))) || (f.key == words.wholeKey && near (f.end()));
    }
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void ProportionStripView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    dragBegun = false;
    dragMark.clear();
    downAt = e.getPosition();
    const auto* s = current();
    if (s == nullptr || ! msAt) return;
    if (e.x < left()) { showMenu(); return; }
    if (const auto* mark = markAt (e.getPosition()))
    {
        if (e.mods.isPopupMenu()) { showMarkMenu (mark->id); return; }
        drag = Drag::mark;
        dragMark = mark->id;
        before = *s;
        return;
    }
    if (e.mods.isPopupMenu()) { showMenu(); return; }
    const auto f = currentFrame();
    const auto near = [&] (double ms) { return std::abs (e.x - x (ms)) <= 5; };
    if (f.key == "span" && near (f.start))                                  drag = Drag::spanStart;
    else if (f.key == "span" && near (f.end()))                             drag = Drag::spanEnd;
    else if (f.key == words.wholeKey && f.isValid() && near (f.end()))      drag = Drag::wholeEnd;
    else                                                                    drag = Drag::span;      // a drag makes a span; a click moves the playhead
    before = *s;
    const double at = juce::jmax (0.0, msAt (e.x));
    pressedMs = mayCatch (e.mods) ? caught (at, true, true) : at;
    anchorMs = mayCatch (e.mods) ? caught (at, false, false) : at;
}

void ProportionStripView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || ! msAt || ! onChange) return;
    if (! dragBegun && e.getPosition().getDistanceFrom (downAt) < 3) return;
    dragBegun = true;
    const bool catching = mayCatch (e.mods);
    const double at = juce::jmax (0.0, msAt (e.x));
    auto next = before;
    if (drag == Drag::mark)
    {
        const auto f = currentFrame();
        const double ms = catching ? caught (at, true, true) : at;
        next.moveMark (dragMark, f.proportionOf (ms));
        onChange (next, false, {});
        if (const auto* mark = next.findMark (dragMark)) setReadout (readoutFor (mark->name, f.at (mark->position)), f.at (mark->position));
    }
    else
    {
        // The frame's own lines move with it: only what the page holds catches it.
        const double ms = catching ? caught (at, false, false) : at;
        if (drag == Drag::span)             next.frameSpan (anchorMs, ms);
        else if (drag == Drag::spanStart)   next.frameSpan (juce::jmin (ms, before.spanEnd - maket::ProportionStrip::shortest), before.spanEnd);
        else if (drag == Drag::spanEnd)     next.frameSpan (before.spanStart, juce::jmax (ms, before.spanStart + maket::ProportionStrip::shortest));
        else                                next.surfaceLength = juce::jmax (maket::ProportionStrip::shortest, ms);
        onChange (next, false, {});
        const auto f = currentFrame();
        const double edge = drag == Drag::spanStart ? f.start : drag == Drag::span && ms < anchorMs ? f.start : f.end();
        setReadout ((f.key == "span" ? "the span: " + preciseTime (f.start) + dash + preciseTime (f.end()) + ", " : words.whole + ": ") + preciseTime (f.length) + " long", edge);
    }
    if (onCaught) onCaught (catching ? caughtAt : -1.0);
    repaint();
}

void ProportionStripView::mouseUp (const juce::MouseEvent&)
{
    const auto was = drag;
    drag = Drag::none;
    const auto mark = dragMark;
    dragMark.clear();
    setReadout ({}, 0.0);
    if (onCaught) onCaught (-1.0);
    if (was == Drag::none) return;
    if (! dragBegun)
    {
        // A click that was no drag moves the playhead, as a click in the ruler.
        if (was != Drag::mark && onPlayheadSet) onPlayheadSet (pressedMs);
        return;
    }
    dragBegun = false;
    const auto* s = current();
    if (s == nullptr || ! onChange) return;
    if (was == Drag::span && ! s->hasSpan()) { onChange (before, true, {}); repaint(); return; }      // too short to be a span: the strip is as it was
    const auto what = was == Drag::mark ? juce::String ("Move a mark") : was == Drag::wholeEnd ? juce::String ("The length the strip measures") : juce::String ("The span of the proportion strip");
    onChange (*s, true, what);
    repaint();
}

void ProportionStripView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto* s = current();
    if (s == nullptr || ! msAt || e.x < left()) return;
    if (const auto* mark = markAt (e.getPosition())) { showMarkMenu (mark->id); return; }
    const auto f = currentFrame();
    if (! f.isValid()) { notice ("The strip has nothing to measure yet.", true); return; }
    double ms = msAt (e.x);
    if (mayCatch (e.mods)) ms = caught (ms, true, true);
    const double at = f.proportionOf (ms);
    if (at < 0.0 || at > 1.0) { notice ("A mark lies inside the frame: between its two ends.", true); return; }
    newMarkAt (at);
}
