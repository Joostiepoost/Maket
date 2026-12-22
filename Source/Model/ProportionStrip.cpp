// ProportionStrip.cpp — see ProportionStrip.h.

#include "ProportionStrip.h"

namespace maket
{

ProportionStrip::ProportionStrip() : denominators (proportion::denominatorsUpTo (20)) {}

void ProportionStrip::frameSpan (double fromMs, double toMs)
{
    spanStart = juce::jmax (0.0, juce::jmin (fromMs, toMs));
    spanEnd = juce::jmax (fromMs, toMs);
    frame = "span";
}

void ProportionStrip::frameNotes (double fromMs, double toMs, const juce::String& what)
{
    notesStart = juce::jmax (0.0, juce::jmin (fromMs, toMs));
    notesEnd = juce::jmax (fromMs, toMs);
    notesName = what;
    frame = "notes";
}

ProportionFrame ProportionStrip::frameInRoll (double reach) const
{
    ProportionFrame f;
    if (frame == "span" && hasSpan())   { f.key = "span"; f.start = spanStart; f.length = spanEnd - spanStart; return f; }
    if (frame == "notes" && hasNotes()) { f.key = "notes"; f.start = notesStart; f.length = notesEnd - notesStart; return f; }
    f.key = "snippet";
    f.start = 0.0;
    f.length = surfaceLength > 0.0 ? surfaceLength : juce::jmax (0.0, reach);
    return f;
}

std::vector<const ProportionMark*> ProportionStrip::marksOf (const juce::String& frameKey) const
{
    std::vector<const ProportionMark*> out;
    for (const auto& m : marks) if (m.frame == frameKey) out.push_back (&m);
    return out;
}

std::vector<double> ProportionStrip::lines (const ProportionFrame& f, double pixelsPerMs) const
{
    std::vector<double> out;
    if (! f.isValid()) return out;
    for (const auto& k : proportion::ticks (denominators, series, f.length * pixelsPerMs, finer))
        out.push_back (f.at (k.position));
    return out;
}

std::vector<double> ProportionStrip::times (const ProportionFrame& f, double pixelsPerMs) const
{
    std::vector<double> out;
    if (! f.isValid()) return out;
    out.push_back (f.start);
    out.push_back (f.end());
    for (double line : lines (f, pixelsPerMs)) out.push_back (line);
    for (const auto* m : marksOf (f.key)) out.push_back (f.at (m->position));
    return out;
}

void ProportionStrip::settleMarks (const juce::String& frameKey)
{
    for (int pass = 0; pass < 16; ++pass)
    {
        bool moved = false;
        for (auto& mark : marks)
        {
            if (mark.frame != frameKey) continue;
            bool names = false;
            for (const auto& other : marks)
                names = names || (other.frame == frameKey && other.id != mark.id && proportion::refersTo (mark.expression, other.name));
            if (! names) continue;
            const auto parsed = proportion::parse (mark.expression, [&] (const juce::String& called) -> std::optional<double>
            {
                for (const auto& other : marks)
                    if (other.frame == frameKey && other.id != mark.id && other.name == called) return other.position;
                return std::nullopt;
            });
            if (! parsed.ok) continue;
            const double at = juce::jlimit (0.0, 1.0, parsed.value);
            if (std::abs (at - mark.position) > 1.0e-12) { mark.position = at; moved = true; }
        }
        if (! moved) break;
    }
}

ProportionMark* ProportionStrip::findMark (const juce::String& markId)
{
    for (auto& m : marks) if (m.id == markId) return &m;
    return nullptr;
}

const ProportionMark* ProportionStrip::findMark (const juce::String& markId) const
{
    for (const auto& m : marks) if (m.id == markId) return &m;
    return nullptr;
}

juce::String ProportionStrip::freeMarkName (const juce::String& frameKey, const juce::String& prefix) const
{
    for (int number = 1;; ++number)
    {
        const auto candidate = prefix + juce::String (number);
        bool taken = false;
        for (const auto& m : marks) taken = taken || (m.frame == frameKey && m.name == candidate);
        if (! taken) return candidate;
    }
}

ProportionMark* ProportionStrip::addMark (const juce::String& frameKey, const juce::String& markName, double position)
{
    const auto wanted = markName.trim().isEmpty() ? freeMarkName (frameKey, "m") : markName.trim();
    if (! proportion::isValidName (wanted)) return nullptr;
    for (const auto& m : marks) if (m.frame == frameKey && m.name == wanted) return nullptr;

    ProportionMark mark;
    juce::Random random;
    for (;;)
    {
        mark.id = "k" + juce::String::toHexString (random.nextInt()).paddedLeft ('0', 8).substring (0, 6);
        bool taken = false;
        for (const auto& m : marks) taken = taken || m.id == mark.id;
        if (! taken) break;
    }
    mark.name = wanted;
    mark.frame = frameKey;
    mark.position = juce::jlimit (0.0, 1.0, position);
    mark.expression = proportion::expressionFor (mark.position, denominators);
    marks.push_back (mark);
    return &marks.back();
}

std::optional<double> ProportionStrip::proportionTyped (const juce::String& key, const juce::String& expression) const
{
    const auto parsed = proportion::parse (expression, [&] (const juce::String& called) -> std::optional<double>
    {
        for (const auto& m : marks) if (m.frame == key && m.name == called) return m.position;
        return std::nullopt;
    });
    if (! parsed.ok) return std::nullopt;
    return parsed.value;
}

juce::Result ProportionStrip::setMark (const juce::String& markId, const juce::String& expression)
{
    auto* mark = findMark (markId);
    if (mark == nullptr) return juce::Result::fail ("That mark is gone.");
    // Other marks of the same frame can be named, never the mark itself or one that names it.
    const auto own = mark->name, frameKey = mark->frame;
    std::function<std::optional<double> (const juce::String&, int)> valueOf = [&] (const juce::String& called, int depth) -> std::optional<double>
    {
        if (called == own || depth > 16) return std::nullopt;
        for (const auto& m : marks)
            if (m.frame == frameKey && m.name == called)
            {
                if (proportion::refersTo (m.expression, own)) return std::nullopt;
                return m.position;
            }
        return std::nullopt;
    };
    const auto parsed = proportion::parse (expression, [&] (const juce::String& called) { return valueOf (called, 0); });
    if (! parsed.ok) return juce::Result::fail (parsed.error);
    if (parsed.value < 0.0 || parsed.value > 1.0) return juce::Result::fail ("A mark lies inside its frame: between 0 and 1.");
    mark->expression = expression.trim();
    mark->position = parsed.value;
    settleMarks (frameKey);
    return juce::Result::ok();
}

void ProportionStrip::moveMark (const juce::String& markId, double position)
{
    if (auto* mark = findMark (markId))
    {
        mark->position = juce::jlimit (0.0, 1.0, position);
        mark->expression = proportion::expressionFor (mark->position, denominators);
        settleMarks (mark->frame);
    }
}

juce::Result ProportionStrip::renameMark (const juce::String& markId, const juce::String& newName)
{
    auto* mark = findMark (markId);
    if (mark == nullptr) return juce::Result::fail ("That mark is gone.");
    const auto wanted = newName.trim();
    if (wanted == mark->name) return juce::Result::ok();
    if (! proportion::isValidName (wanted))
        return juce::Result::fail ("A mark's name begins with a letter and has letters, digits and _ only; phi, golden, pi, sqrt and of are taken.");
    for (const auto& m : marks)
        if (m.frame == mark->frame && m.name == wanted) return juce::Result::fail ("This frame has a mark called " + wanted + " already.");
    const auto old = mark->name, frameKey = mark->frame;
    mark->name = wanted;
    for (auto& m : marks)
        if (m.frame == frameKey) m.expression = proportion::replaceName (m.expression, old, wanted);
    return juce::Result::ok();
}

void ProportionStrip::removeMark (const juce::String& markId)
{
    // What named it keeps its place, written as a number.
    if (const auto* mark = findMark (markId))
    {
        const auto gone = mark->name, frameKey = mark->frame;
        for (auto& m : marks)
            if (m.frame == frameKey && m.id != markId && proportion::refersTo (m.expression, gone))
                m.expression = proportion::expressionFor (m.position, denominators);
    }
    marks.erase (std::remove_if (marks.begin(), marks.end(), [&] (const ProportionMark& m) { return m.id == markId; }), marks.end());
}

void ProportionStrip::removeMarksOf (const juce::String& frameKey)
{
    marks.erase (std::remove_if (marks.begin(), marks.end(), [&] (const ProportionMark& m) { return m.frame == frameKey; }), marks.end());
}

int ProportionStrip::splitIntoMarks (const juce::String& frameKey, const juce::String& ratio, const juce::String& prefix)
{
    const auto parts = proportion::parseParts (ratio);
    if (parts.isEmpty()) return 0;
    const auto lead = proportion::isValidName (prefix.trim() + "1") ? prefix.trim() : juce::String ("r");
    int made = 0;
    for (const auto& boundary : proportion::partBoundaries (parts))
    {
        const auto value = proportion::parse (boundary);
        if (! value.ok) continue;
        if (auto* mark = addMark (frameKey, freeMarkName (frameKey, lead), value.value))
        {
            mark->expression = boundary;
            ++made;
        }
    }
    return made;
}

juce::var ProportionStrip::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("shown", shown); o->setProperty ("frame", frame);
    o->setProperty ("surfaceLength", surfaceLength);
    o->setProperty ("spanStart", spanStart); o->setProperty ("spanEnd", spanEnd);
    if (hasNotes() || notesName.isNotEmpty())
    {
        o->setProperty ("notesStart", notesStart); o->setProperty ("notesEnd", notesEnd); o->setProperty ("notesName", notesName);
    }
    o->setProperty ("denominators", proportion::formatList (denominators));
    o->setProperty ("finer", finer); o->setProperty ("series", series); o->setProperty ("snap", snap);
    juce::Array<juce::var> markList;
    for (const auto& m : marks)
    {
        auto* k = new juce::DynamicObject();
        k->setProperty ("id", m.id); k->setProperty ("name", m.name); k->setProperty ("frame", m.frame);
        k->setProperty ("proportion", m.expression); k->setProperty ("at", m.position);
        markList.add (juce::var (k));
    }
    o->setProperty ("marks", markList);
    return juce::var (o);
}

void ProportionStrip::readVar (const juce::var& value, const juce::String& whole, const std::function<bool (const juce::String&)>& frameIsThere)
{
    *this = ProportionStrip();
    frame = whole;
    auto* o = value.getDynamicObject();
    if (o == nullptr) return;
    shown = ! o->hasProperty ("shown") || (bool) o->getProperty ("shown");
    surfaceLength = juce::jmax (0.0, (double) o->getProperty ("surfaceLength"));
    spanStart = juce::jmax (0.0, (double) o->getProperty ("spanStart"));
    spanEnd = juce::jmax (spanStart, (double) o->getProperty ("spanEnd"));
    notesStart = juce::jmax (0.0, (double) o->getProperty ("notesStart"));
    notesEnd = juce::jmax (notesStart, (double) o->getProperty ("notesEnd"));
    notesName = o->getProperty ("notesName").toString();
    if (o->hasProperty ("denominators")) denominators = proportion::parseList (o->getProperty ("denominators").toString());
    finer = ! o->hasProperty ("finer") || (bool) o->getProperty ("finer");
    series = o->getProperty ("series").toString();
    snap = ! o->hasProperty ("snap") || (bool) o->getProperty ("snap");
    const auto there = [&] (const juce::String& key) { return key == whole || key == "span" || (frameIsThere && frameIsThere (key)); };
    const auto wanted = o->getProperty ("frame").toString();
    frame = there (wanted) ? wanted : whole;
    if (auto* list = o->getProperty ("marks").getArray())
        for (const auto& v : *list)
        {
            ProportionMark m;
            m.id = v["id"].toString(); m.name = v["name"].toString(); m.frame = v["frame"].toString();
            m.expression = v["proportion"].toString();
            m.position = juce::jlimit (0.0, 1.0, (double) v["at"]);
            if (m.id.isNotEmpty() && proportion::isValidName (m.name) && there (m.frame)) marks.push_back (m);
        }
}

bool ProportionStrip::operator== (const ProportionStrip& o) const
{
    const auto same = [] (double a, double b) { return juce::exactlyEqual (a, b); };
    if (shown != o.shown || frame != o.frame || ! same (surfaceLength, o.surfaceLength) || ! same (spanStart, o.spanStart) || ! same (spanEnd, o.spanEnd)
        || ! same (notesStart, o.notesStart) || ! same (notesEnd, o.notesEnd) || notesName != o.notesName || denominators.size() != o.denominators.size()
        || finer != o.finer || series != o.series || snap != o.snap || marks.size() != o.marks.size()) return false;
    for (int i = 0; i < denominators.size(); ++i)
        if (! same (denominators[i], o.denominators[i])) return false;
    for (size_t i = 0; i < marks.size(); ++i)
    {
        const auto& a = marks[i];
        const auto& b = o.marks[i];
        if (a.id != b.id || a.name != b.name || a.frame != b.frame || a.expression != b.expression || ! same (a.position, b.position)) return false;
    }
    return true;
}

double timeFromText (const juce::String& typed)
{
    auto text = typed.trim().removeCharacters ("\"").replaceCharacter (',', '.');
    if (text.endsWithIgnoreCase ("s")) text = text.dropLastCharacters (1).trim();
    if (text.isEmpty()) return -1.0;
    const auto isNumber = [] (const juce::String& t) { return t.isNotEmpty() && t.containsOnly ("0123456789.") && t.retainCharacters (".").length() <= 1 && t != "."; };
    const int cut = text.indexOfAnyOf ("':");
    if (cut < 0) return isNumber (text) ? text.getDoubleValue() * 1000.0 : -1.0;
    const auto minutes = text.substring (0, cut).trim(), seconds = text.substring (cut + 1).trim();
    if (! minutes.containsOnly ("0123456789") || minutes.isEmpty()) return -1.0;
    if (seconds.isNotEmpty() && ! isNumber (seconds)) return -1.0;
    const double s = seconds.getDoubleValue();
    if (s >= 60.0) return -1.0;
    return (minutes.getIntValue() * 60.0 + s) * 1000.0;
}

double snapTime (double ms, const std::vector<double>& targets, double reach, double* caught)
{
    double best = reach, result = ms, target = -1.0;
    for (double t : targets)
        if (std::abs (t - ms) <= best) { best = std::abs (t - ms); result = t; target = t; }
    if (caught != nullptr) *caught = target;
    return result;
}

Catch catchTime (double ms, const std::vector<double>& holds, const std::vector<double>& lines, double reach)
{
    Catch c;
    double at = -1.0;
    double to = snapTime (ms, holds, reach, &at);
    if (at < 0.0 && ! lines.empty()) to = snapTime (ms, lines, reach * 0.75, &at);
    if (at >= 0.0) { c.shift = to - ms; c.at = at; }
    return c;
}

Catch catchStretch (double start, double end, const std::vector<double>& holds, const std::vector<double>& lines, double reach)
{
    const auto byStart = catchTime (start, holds, lines, reach);
    auto byEnd = catchTime (end, holds, lines, reach);
    byEnd.end = true;
    if (byStart.caught() && (! byEnd.caught() || std::abs (byStart.shift) <= std::abs (byEnd.shift))) return byStart;
    if (byEnd.caught() && start + byEnd.shift >= 0.0) return byEnd;
    return {};
}

} // namespace maket
