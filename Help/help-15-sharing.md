# Maket on another Mac

Maket is shared as its source: a colleague builds it on their own Mac from the repository. This topic is for the one who builds, and for the one who sends a project along.

## Building Maket

Maket runs on macOS on a Mac with an Apple processor. It needs Xcode (opened once, its licence accepted), Homebrew, and CMake (brew install cmake). In Terminal:

    git clone https://github.com/Joostiepoost/Maket.git
    cd Maket
    ./build.sh

The first build downloads JUCE and Verovio and takes some minutes; later builds are fast. The app opens when the build is done and lies at build/Maket_artefacts/Release/Maket.app. It can be dragged to the Applications folder.

- ./build.sh tests builds and runs Maket's own checks, and ends with the line All checks passed. Its report is Measurements/report.md.
- To get a newer Maket: git pull, then ./build.sh again.
- If Terminal answers "permission denied": chmod +x build.sh, once.

## The first start

On a Mac that never ran Maket nothing is set: no ePlayer address, no folders, no project. Maket opens all the same, says so on its start panel, and shows the topic Getting started, which goes through what there is to set. Without conTimbre everything but the conTimbre voices plays.

When the ePlayer or a patch of the open engine runs on another computer, macOS may ask once whether Maket may find devices on the local network: Maket sends its OSC messages there. Maket records nothing and sends nothing anywhere else.

## What is not in Maket

- conTimbre. Each user needs their own conTimbre and its ePlayer for Max.
- Soundfonts. Bring your own .sf2 files into a project.
- Plugins. Maket finds the Audio Units and VST3 instruments of the Mac it runs on.
- Max and bach are not needed to run Maket. They are needed for the ePlayer, and to open a project's snippets in bach.roll.

## Sending a project along

A project is a folder: zip it and send it. The other Mac opens it with Open project, wherever the folder is put.

- It holds the snippets, the sounds, the soundfonts, the build surface, the instruments with the ePlayer's address and numbers, and the plugins' settings.
- It does not hold the plugins themselves or the conTimbre orchestra. An instrument whose plugin is not on the other Mac says so and stays silent; its settings are kept for the Mac that has it. Send the orchestra file along for the ePlayer.
- The ePlayer's address travels with the project. When the ePlayer runs on another computer there, change it on Utilities > Instruments.
- Scripts are files in the Scripts folder of the preferences, presets are exported from the Edition panel, quantize sets and keys are kept on the Mac: send along the ones the work needs.

## The licence

Maket is free software under the GNU Affero General Public License, version 3: you may use, study, change and pass it on under that same licence, and it comes without any warranty. About Maket names what it is built on; the last topic of this Help is the licence in full.

## For those who read the source

The README of the repository tells how the source is laid out, how each build stage was tested, and how the checks are run. Model, formats, engines and notation hold no interface code, so that the test program builds them without the window.
