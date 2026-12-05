#pragma once

#ifndef CV_SHADOW_H
#define CV_SHADOW_H

#include <vector>

//
// Shadow decisions: a unit's decision (CvUnitAI::AI_update()) run so that it changes nothing
// in the game and only says what it would do first. This is the groundwork for deciding on
// worker threads, or ahead of time, and acting later on the main thread.
//
// Every function through which a decision changes the game has SHADOW_EFFECT at its top. In
// a shadow decision (MODE_SHADOW) the function then returns at once, and the effect is noted:
// how many effects there were, the kind of the first and, if that was
// CvSelectionGroup::pushMission(), the mission. The decision's code runs on to its end; what
// it works out after its first effect is not to be trusted, since the game did not change
// under it.
//
// A shadow decision can stand for the real one only if it had no effect at all, or exactly
// one and that a mission: the real decision then pushes that mission and does nothing else.
//
// MODE_RECORD is for comparing: the decision runs for real, and the effects it starts
// itself (not those inside another effect) are noted the same way.
//
// SHADOW_TEST=1 (a global define, profile builds) runs every decision of the unit AI in the
// shadow first and then for real, and counts how they compare: the rows "shadow ...". The
// game is the same game with it.
//
enum ShadowEffectTypes
{
	SHADOW_MISSION,		// CvSelectionGroup::pushMission()
	SHADOW_ORDERS,		// another change to a group's orders: its queue, activity, automation, mission AI
	SHADOW_GROUP,		// units joining, leaving, splitting or merging groups, loading or unloading
	SHADOW_UNIT,		// a unit changed directly: moved, hurt, killed, promoted, its moves, its AI type
	SHADOW_ACTION,		// a unit's action done directly, not through a mission
	SHADOW_PLAYER,		// gold, a war declared or planned, a city's AI counts
	SHADOW_RANDOM,		// a number drawn from the game's random stream
	SHADOW_NESTED,		// another group's decision begun inside this one
	SHADOW_CACHE,		// a value the game works out when first asked and keeps for the turn
	SHADOW_EXE,			// a question to one of the exe's pathfinders, whose answers depend on what it was asked before

	NUM_SHADOW_EFFECTS
};

struct ShadowMission
{
	int iGroupOwner;
	int iGroupID;
	int eMission;
	int iData1;
	int iData2;
	int iFlags;
	bool bAppend;
	bool bManual;
	int eMissionAI;
	int iMissionAIPlotX;
	int iMissionAIPlotY;
	int iMissionAIUnitOwner;
	int iMissionAIUnitID;

	bool operator==(const ShadowMission& kOther) const
	{
		return ((iGroupOwner == kOther.iGroupOwner) && (iGroupID == kOther.iGroupID) && (eMission == kOther.eMission) && (iData1 == kOther.iData1)
			&& (iData2 == kOther.iData2) && (iFlags == kOther.iFlags) && (bAppend == kOther.bAppend) && (bManual == kOther.bManual)
			&& (eMissionAI == kOther.eMissionAI) && (iMissionAIPlotX == kOther.iMissionAIPlotX) && (iMissionAIPlotY == kOther.iMissionAIPlotY)
			&& (iMissionAIUnitOwner == kOther.iMissionAIUnitOwner) && (iMissionAIUnitID == kOther.iMissionAIUnitID));
	}
};

struct ShadowResult
{
	int iEffects;			// the effects the decision started itself
	int eFirst;				// the kind of the first, or -1
	unsigned int uiKinds;	// a bit for each kind there was
	unsigned int uiCacheSites;	// a bit for each place a kept value was asked for
	ShadowMission kMission;	// the first effect, if it was a mission
};

namespace CvShadow
{
	enum { MODE_OFF, MODE_SHADOW, MODE_RECORD };

	extern int g_iMode;
	extern int g_iDepth;			// MODE_RECORD: effects under way
	extern ShadowResult g_kResult;
	extern ShadowMission g_kMission;	// the mission of the pushMission() now beginning

	void begin(int iMode);
	void end(ShadowResult* pResult);

	// An effect of this kind begins. true if it must not happen: a shadow decision is under way.
	bool enter(int eKind);
	inline void leave() { g_iDepth--; }

	inline bool isShadow() { return (g_iMode == MODE_SHADOW); }

	// A value that is worked out when first asked for and then kept for the turn is about
	// to be worked out. A shadow decision must not fix it earlier than the game does, so
	// it has what is kept set aside first (keep()): the value is worked out and kept as
	// usual, the decision reads it, and when the shadow decision ends what was kept before
	// is put back. iSite says which value, for the test's rows.
	void cache(int iSite);

	// Something of this kind is about to be asked or done that is noted but is not one of
	// the things the decision does. true if it must not be: a shadow decision is under way.
	bool note(int eKind);
	void keep(const void* pMemory, unsigned int uiBytes);
	void keepInts(const std::vector<int>* paiInts);
}

class CvShadowEffect
{
public:
	CvShadowEffect(int eKind) : m_bSuppressed(false), m_bEntered(false)
	{
		if (CvShadow::g_iMode != CvShadow::MODE_OFF)
		{
			m_bSuppressed = CvShadow::enter(eKind);
			m_bEntered = !m_bSuppressed;
		}
	}
	~CvShadowEffect()
	{
		if (m_bEntered)
		{
			CvShadow::leave();
		}
	}
	bool isSuppressed() const { return m_bSuppressed; }

private:
	bool m_bSuppressed;
	bool m_bEntered;
};

// at the top of a function that changes the game: see above
#define SHADOW_EFFECT(kind) CvShadowEffect kShadowEffect(kind); if (kShadowEffect.isSuppressed()) return
#define SHADOW_EFFECT_VALUE(kind, value) CvShadowEffect kShadowEffect(kind); if (kShadowEffect.isSuppressed()) return (value)

// where such a value is worked out: see CvShadow::cache()
// where one of the exe's pathfinders is asked: a shadow decision gets this value in place of the answer
#define SHADOW_EXE(...) if ((CvShadow::g_iMode != CvShadow::MODE_OFF) && CvShadow::note(SHADOW_EXE)) return __VA_ARGS__
#define SHADOW_CACHE(site) if (CvShadow::g_iMode != CvShadow::MODE_OFF) CvShadow::cache(site)
#define SHADOW_KEEP(lvalue) if (CvShadow::g_iMode == CvShadow::MODE_SHADOW) CvShadow::keep(&(lvalue), sizeof(lvalue))
#define SHADOW_KEEP_ARRAY(pointer, count) if (CvShadow::g_iMode == CvShadow::MODE_SHADOW) CvShadow::keep((pointer), (count) * sizeof(*(pointer)))
#define SHADOW_KEEP_INTS(vector) if (CvShadow::g_iMode == CvShadow::MODE_SHADOW) CvShadow::keepInts(&(vector))

#endif
