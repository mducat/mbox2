#include "MtsEspMaster.h"

#include <mbox/midi/MicrotonalOutput.h>

#include <juce_core/juce_core.h>

#include <cmath>

#if MBOX_WITH_MTS_ESP
 #include <libMTSMaster.h>
#endif

namespace mbox
{

MtsEspMaster::~MtsEspMaster()
{
    setActive (false);
}

bool MtsEspMaster::libraryInstalled()
{
   #if ! MBOX_WITH_MTS_ESP
    return false;
   #elif JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
        .getChildFile ("Common Files").getChildFile ("MTS-ESP").getChildFile ("LIBMTS.dll").existsAsFile();
   #elif JUCE_MAC
    return juce::File ("/Library/Application Support/MTS-ESP/libMTS.dylib").existsAsFile();
   #else
    return juce::File ("/usr/local/lib/libMTS.so").existsAsFile();
   #endif
}

void MtsEspMaster::setActive (bool shouldBeActive)
{
    wanted = shouldBeActive;
   #if MBOX_WITH_MTS_ESP
    if (shouldBeActive && ! registered && libraryInstalled() && MTS_CanRegisterMaster())
    {
        MTS_RegisterMaster();
        registered = true;
        sendTuning();
    }
    else if (! shouldBeActive && registered)
    {
        MTS_DeregisterMaster();
        registered = false;
    }
   #endif
}

void MtsEspMaster::retry()
{
    if (wanted && ! registered)
        setActive (true);
}

void MtsEspMaster::setTuning (const theory::Tuning& t)
{
    tuning = t;
    if (registered)
        sendTuning();
}

void MtsEspMaster::sendTuning()
{
   #if MBOX_WITH_MTS_ESP
    const auto hz = midi::mappedKeyFrequencies (tuning);
    MTS_SetNoteTunings (hz.data());
    MTS_SetScaleName (tuning.name().c_str());
    MTS_SetPeriodRatio (std::pow (2.0, tuning.periodCents() / 1200.0));
    // Key 60 is middle C, the pattern repeats every `divisions` keys from there.
    const int n = tuning.divisions();
    MTS_SetMapSize (static_cast<signed char> (n <= 127 ? n : -1));
    MTS_SetMapStartKey (static_cast<signed char> (n <= 127 ? 60 % n : -1));
    MTS_SetRefKey (60);
   #endif
}

MtsEspMaster::Status MtsEspMaster::status() const
{
    if (registered)
        return Status::connected;
    if (! wanted)
        return Status::off;
    if (! libraryInstalled())
        return Status::unavailable;
    return Status::otherMaster;
}

int MtsEspMaster::numClients() const
{
   #if MBOX_WITH_MTS_ESP
    return registered ? MTS_GetNumClients() : 0;
   #else
    return 0;
   #endif
}

} // namespace mbox
