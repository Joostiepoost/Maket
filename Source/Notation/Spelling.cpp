// Spelling.cpp

#include "Spelling.h"

#include <cmath>

namespace maket::notation
{

namespace
{
    // The accidental of each eighth-tone step of an octave from C, in eighths of a tone (bach's table for C major, "auto").
    constexpr int table[48] =
    {
        0, 1, 2, 3,  4, -3, -2, -1,      // C ... C#, then towards D
        0, 1, 2, 3, -4, -3, -2, -1,      // D ... then Eb, towards E
        0, 1, 2, -1,                     // E, then F an eighth tone low
        0, 1, 2, 3,  4, -3, -2, -1,      // F ... F#, towards G
        0, 1, 2, 3, -4, -3, -2, -1,      // G ... then Ab, towards A
        0, 1, 2, 3, -4, -3, -2, -1,      // A ... then Bb, towards B
        0, 1, 2, -1                      // B, then C an eighth tone low
    };

    // Eighth-tone step of each natural note from C, and one octave further.
    constexpr int naturals[8] = { 0, 8, 16, 20, 28, 36, 44, 48 };
}

Spelling spell (double cents, int toneDivision)
{
    if (toneDivision != 2 && toneDivision != 4) toneDivision = 8;

    const double octave = std::floor (cents / 1200.0);
    const double stepCents = 200.0 / toneDivision;
    const long numSteps = 6L * toneDivision;

    long gridStep = std::lround ((cents - 1200.0 * octave) / stepCents);    // halves away from zero, as C's round()
    long octaves = (long) octave - 5;                                       // bach's octave 5 begins at middle C
    if (gridStep >= numSteps) { gridStep -= numSteps; ++octaves; }

    const int step48 = (int) (gridStep * 48 / numSteps);
    const int alteration = table[step48];
    int natural48 = step48 - alteration;                                    // 48: the C of the next octave

    int degree = 0;
    while (degree < 7 && naturals[degree] != natural48) ++degree;
    if (degree == 7) { degree = 0; ++octaves; }

    return { (int) octaves * 7 + degree, alteration };
}

double centsOf (const Spelling& s)
{
    const int octaves = (int) std::floor (s.steps / 7.0);
    const int degree = s.steps - octaves * 7;
    return 6000.0 + 1200.0 * octaves + 25.0 * (naturals[degree] + s.alteration);
}

Spelling spellAs (const juce::String& pitchName, double cents, int toneDivision)
{
    const auto automatic = spell (cents, toneDivision);
    const auto name = pitchName.trim();
    if (name.length() < 2) return automatic;

    const int degree = juce::String ("CDEFGAB").indexOfChar (juce::CharacterFunctions::toUpperCase (name[0]));
    if (degree < 0) return automatic;

    // After the letter the accidentals, then the octave (middle C is C5).
    int i = 1;
    while (i < name.length() && ! juce::CharacterFunctions::isDigit (name[i]) && name[i] != '-') ++i;
    int end = i;
    if (end < name.length() && name[end] == '-') ++end;
    const int firstDigit = end;
    while (end < name.length() && juce::CharacterFunctions::isDigit (name[end])) ++end;
    if (end == firstDigit) return automatic;
    const int octave = name.substring (i, end).getIntValue();

    Spelling named { (octave - 5) * 7 + degree, 0 };
    const double off = (centsOf (automatic) - centsOf (named)) / 25.0;
    const int alteration = (int) std::lround (off);
    if (std::abs (off - alteration) > 1.0e-6 || std::abs (alteration) > 8) return automatic;
    named.alteration = alteration;
    return named;
}

Accidental accidentalOf (int alteration)
{
    switch (alteration)
    {
        case 1:  return Accidental::naturalUp;
        case 2:  return Accidental::quarterSharp;
        case 3:  return Accidental::quarterSharpUp;
        case 4:  return Accidental::sharp;
        case -1: return Accidental::naturalDown;
        case -2: return Accidental::quarterFlat;
        case -3: return Accidental::quarterFlatDown;
        case -4: return Accidental::flat;
        case 5:  return Accidental::sharpUp;
        case 6:  return Accidental::sesquiSharp;
        case 7:  return Accidental::sesquiSharpUp;
        case 8:  return Accidental::doubleSharp;
        case -5: return Accidental::flatDown;
        case -6: return Accidental::sesquiFlat;
        case -7: return Accidental::sesquiFlatDown;
        case -8: return Accidental::doubleFlat;
        default: return Accidental::none;
    }
}

juce::String spellingName (const Spelling& s)
{
    static const char* letters[7] = { "C", "D", "E", "F", "G", "A", "B" };
    static const char* words[17] = { " double flat", " seven eighths flat", " three quarters flat", " five eighths flat",
                                     " flat", " three eighths flat", " quarter flat", " eighth flat", "",
                                     " eighth sharp", " quarter sharp", " three eighths sharp", " sharp",
                                     " five eighths sharp", " three quarters sharp", " seven eighths sharp", " double sharp" };
    const int octaves = (int) std::floor (s.steps / 7.0);
    const int degree = s.steps - octaves * 7;
    const int a = s.alteration < -8 ? -8 : s.alteration > 8 ? 8 : s.alteration;
    return juce::String (letters[degree]) + juce::String (octaves + 5) + words[a + 8];
}

juce::String shortName (const Spelling& s)
{
    static const char* letters[7] = { "C", "D", "E", "F", "G", "A", "B" };
    static const char* parts[8] = { "", "1/8", "1/4", "3/8", "1/2", "5/8", "3/4", "7/8" };
    const int octaves = (int) std::floor (s.steps / 7.0);
    const int degree = s.steps - octaves * 7;
    const int a = s.alteration < -8 ? -8 : s.alteration > 8 ? 8 : s.alteration;
    const juce::String letter (letters[degree]), octave (octaves + 5);
    if (a == 0)  return letter + octave;
    if (a == 4)  return letter + "#" + octave;
    if (a == -4) return letter + "b" + octave;
    if (a == 8)  return letter + "##" + octave;
    if (a == -8) return letter + "bb" + octave;
    return letter + octave + (a > 0 ? " +" : " -") + parts[a > 0 ? a : -a];
}

std::vector<Spelling> spellings (double cents, int toneDivision)
{
    const auto automatic = spell (cents, toneDivision);
    std::vector<Spelling> found { automatic };
    const double shown = centsOf (automatic);
    for (int steps = automatic.steps - 1; steps <= automatic.steps + 1; ++steps)
    {
        if (steps == automatic.steps) continue;
        const double off = (shown - centsOf ({ steps, 0 })) / 25.0;
        const int alteration = (int) std::lround (off);
        if (std::abs (off - alteration) < 1.0e-6 && std::abs (alteration) <= 8) found.push_back ({ steps, alteration });
    }
    // The smaller sign first: D flat before B double sharp. (The lower note first where both are as large.)
    if (found.size() == 3 && std::abs (found[2].alteration) < std::abs (found[1].alteration)) std::swap (found[1], found[2]);
    return found;
}

juce::String pitchNameFor (const Spelling& drawn, double cents)
{
    const double off = (cents - centsOf ({ drawn.steps, 0 })) / 25.0;
    int eighths = (int) std::lround (off);
    if (std::abs (off - eighths) > 1.0e-6 || std::abs (eighths) > 12) return {};

    static const char* letters[7] = { "C", "D", "E", "F", "G", "A", "B" };
    const int octaves = (int) std::floor (drawn.steps / 7.0);
    const int degree = drawn.steps - octaves * 7;
    juce::String name (letters[degree]);
    const bool up = eighths > 0;
    eighths = std::abs (eighths);
    while (eighths >= 4) { name << (up ? "#" : "b"); eighths -= 4; }
    if (eighths >= 2)    { name << (up ? "q" : "d"); eighths -= 2; }
    if (eighths >= 1)      name << (up ? "^" : "v");
    return name + juce::String (octaves + 5);
}

} // namespace maket::notation
