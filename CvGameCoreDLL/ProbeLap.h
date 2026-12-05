#pragma once

// Lap timers for profile builds: PROBE_LAP(kLap, name) adds the time since the lap before it
// (or since kLap was made) to the row called name. The time also stays in whatever scope is
// open. MOVE_LAP does the same for the parts of a unit's move, into one of two rows: the
// moves made by CvSelectionGroup::groupMove() and the moves made elsewhere (a unit appears,
// dies, is carried).

#ifdef BRIDGED_PROFILE

extern int g_iMoveProbeDepth;	// above 0 inside CvSelectionGroup::groupMove()

class ProbeLap
{
public:
	ProbeLap() : m_uiLast(bridgedProfileTicks()) {}
	void lap(BridgedProfileSample* pSample)
	{
		const unsigned long long uiNow = bridgedProfileTicks();
		bridgedProfileAdd(pSample, uiNow - m_uiLast);
		m_uiLast = bridgedProfileTicks();
	}
private:
	unsigned long long m_uiLast;
};

#define PROBE_LAP_START(kLap) ProbeLap kLap;
#define PROBE_LAP(kLap, name) { static BridgedProfileSample kLapSample = { name }; kLap.lap(&kLapSample); }
#define MOVE_LAP(kLap, name) { static BridgedProfileSample aLapSample[2] = { { "move, in groupMove: " name }, { "move, elsewhere: " name } }; kLap.lap(&aLapSample[(g_iMoveProbeDepth > 0) ? 0 : 1]); }

#else

#define PROBE_LAP_START(kLap)
#define PROBE_LAP(kLap, name)
#define MOVE_LAP(kLap, name)

#endif
