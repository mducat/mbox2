#pragma once

#include <mbox/theory/Tuning.h>

namespace mbox
{

/**
    The plugin as an MTS-ESP master (ODDSound): every MTS-ESP client synth of
    the session (Surge XT, Vital, Pigments, u-he, Serum 2, Kontakt...) plays
    the 128 MIDI keys tuned to the current tuning, middle C on key 60 (one
    key per note, the "touches mappées" output mode).

    The MTS-ESP library (libMTS) is a free system library installed by
    ODDSound's installers (or MTS-ESP Mini); it is loaded at run time, so
    without it this class just reports `unavailable`. Only one master may
    exist in a session: another one (MTS-ESP Mini, another Music Box 2...)
    is reported as `otherMaster`. Message thread only.
*/
class MtsEspMaster
{
public:
    enum class Status
    {
        off,          // not asked to connect
        unavailable,  // libMTS not installed (or built without MTS-ESP)
        otherMaster,  // another master is registered
        connected
    };

    MtsEspMaster() = default;
    ~MtsEspMaster();

    /** Registers as the master (when possible) or deregisters. */
    void setActive (bool shouldBeActive);
    bool isActive() const noexcept { return registered; }

    /** Tries again to register when it was wanted but another master was there. */
    void retry();

    /** Sends the tuning to the clients (kept and re-sent on registration). */
    void setTuning (const theory::Tuning&);

    Status status() const;

    /** Number of connected client plugins (0 when not connected). */
    int numClients() const;

    /** True when the MTS-ESP library is installed on this computer. */
    static bool libraryInstalled();

private:
    void sendTuning();

    theory::Tuning tuning;
    bool wanted = false, registered = false;
};

} // namespace mbox
