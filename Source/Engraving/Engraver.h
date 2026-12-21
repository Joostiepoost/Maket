// Engraver.h — stage 11d: MusicXML drawn as engraved music.
//
// The drawing is done by Verovio (version 6.4.1, the engraving library of
// the RISM Digital Center, LGPL 3; github.com/rism-digital/verovio), which
// is built into Maket for this one purpose: the preview of a quantized roll.
// Verovio reads the very MusicXML text that Maket writes (Formats/MusicXml.h)
// and gives a picture as SVG: one system, as long as the music.
//
// This file is all the rest of Maket knows of Verovio. It uses the standard
// library only, because Verovio needs a newer C++ than Maket's own code
// (C++20) and is built apart, without Maket's warnings.
//
// Verovio reads its music fonts from a folder (`data` in its source). The
// build puts a copy in the app; `dataFolder` is where it stands.

#pragma once

#include <string>

namespace maket::engraver
{

struct Options
{
    int scale = 40;             // per cent of Verovio's own size: 40 is a staff about 29 points high
    bool oneSystem = true;      // all measures on one line (false: lines no wider than `pageWidth`)
    int pageWidth = 2100;       // in Verovio's units, when the music is broken into lines
};

struct Engraved
{
    bool ok = false;
    std::string svg;            // the picture
    std::string trouble;        // when not ok: why
    std::string log;            // what Verovio remarked while reading (empty: nothing)
};

/** "6.4.1". */
std::string version();

/** One at a time (a second call waits for the first). The first call reads the fonts and takes a little longer. */
Engraved engrave (const std::string& musicXml, const std::string& dataFolder, const Options& = {});

} // namespace maket::engraver
