// selectionGroupAI.cpp

#include "CvGameCoreDLL.h"
#include "CvShadow.h"
#include "CvSelectionGroupAI.h"
#include "CvPlayerAI.h"
#include "CvUnitAI.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvTeamAI.h"
#include "CvDLLEntityIFaceBase.h"
#include "CvGameCoreUtils.h"
#include "FProfiler.h"
#include "CVInfos.h"
#include "CvCityAI.h"
#include "CvGameAI.h"

// Public Functions...

CvSelectionGroupAI::CvSelectionGroupAI()
{
	AI_reset();
}


CvSelectionGroupAI::~CvSelectionGroupAI()
{
	AI_uninit();
}


void CvSelectionGroupAI::AI_init()
{
	AI_reset();

	//--------------------------------
	// Init other game data
}


void CvSelectionGroupAI::AI_uninit()
{
}


void CvSelectionGroupAI::AI_reset()
{
	AI_uninit();

	m_iMissionAIX = INVALID_PLOT_COORD;
	m_iMissionAIY = INVALID_PLOT_COORD;

	m_bForceSeparate = false;

	m_eMissionAIType = NO_MISSIONAI;

	m_missionAIUnit.reset();

	m_bGroupAttack = false;
	m_iGroupAttackX = -1;
	m_iGroupAttackY = -1;
}


void CvSelectionGroupAI::AI_separate()
{
	SHADOW_EFFECT(SHADOW_GROUP);	// see CvShadow.h
	CLLNode<IDInfo>* pEntityNode;
	CvUnit* pLoopUnit;

	pEntityNode = headUnitNode();

	while (pEntityNode != NULL)
	{
		pLoopUnit = ::getUnit(pEntityNode->m_data);
		pEntityNode = nextUnitNode(pEntityNode);

		pLoopUnit->joinGroup(NULL);
		if (pLoopUnit->plot()->getTeam() == getTeam())
		{
			pLoopUnit->getGroup()->pushMission(MISSION_SKIP);
		}
	}
}

void CvSelectionGroupAI::AI_seperateNonAI(UnitAITypes eUnitAI)
{
	CLLNode<IDInfo>* pEntityNode;
	CvUnit* pLoopUnit;

	pEntityNode = headUnitNode();

	while (pEntityNode != NULL)
	{
		pLoopUnit = ::getUnit(pEntityNode->m_data);
		pEntityNode = nextUnitNode(pEntityNode);
		if (pLoopUnit->AI_getUnitAIType() != eUnitAI)
		{
			pLoopUnit->joinGroup(NULL);
			if (pLoopUnit->plot()->getTeam() == getTeam())
			{
				pLoopUnit->getGroup()->pushMission(MISSION_SKIP);
			}
		}
	}
}

void CvSelectionGroupAI::AI_seperateAI(UnitAITypes eUnitAI)
{
	CLLNode<IDInfo>* pEntityNode;
	CvUnit* pLoopUnit;

	pEntityNode = headUnitNode();

	while (pEntityNode != NULL)
	{
		pLoopUnit = ::getUnit(pEntityNode->m_data);
		pEntityNode = nextUnitNode(pEntityNode);
		if (pLoopUnit->AI_getUnitAIType() == eUnitAI)
		{
			pLoopUnit->joinGroup(NULL);
			if (plot()->getTeam() == getTeam())
			{
				pLoopUnit->getGroup()->pushMission(MISSION_SKIP);
			}
		}
	}
}
// Returns true if the group has become busy...
#ifdef BRIDGED_PROFILE
#include <map>
#include <stdio.h>

//
// A probe for profile builds: what each call of AI_update() for a group ready to move ended
// in, with the time it took, by where the owner's team stands (CvTeam::getPeaceState()) and
// by whether an enemy unit that can attack is within four plots. It changes nothing.
//
// The outcomes, judged by the group's head unit:
//   gone            the unit no longer exists (it died, founded a city, was used up...)
//   moved           it is on another plot
//   stayed, working it is on the same plot and its group has a mission queued (a build, say)
//   stayed, acted   same plot, no mission, but it spent moves, took damage or attacked
//   stayed idle     same plot, no mission, nothing spent; "as last turn" when the same unit
//                   also stayed idle on this plot on the game turn before
//
static bool peaceProbeUpdate(CvSelectionGroupAI* pGroup)
{
	enum { OUTCOME_GONE, OUTCOME_MOVED, OUTCOME_WORKING, OUTCOME_ACTED, OUTCOME_IDLE_NEW, OUTCOME_IDLE_REPEAT, NUM_OUTCOMES };
	static const char* const aszState[NUM_PEACE_STATES] = { "peace", "preparing", "war", "barbarians and minors" };
	static const char* const aszOutcome[NUM_OUTCOMES] = { "gone", "moved", "stayed, working", "stayed, acted", "stayed idle, first turn", "stayed idle, as last turn" };
	static BridgedProfileSample aSamples[NUM_PEACE_STATES][2][NUM_OUTCOMES];
	static BridgedProfileSample aIdleSamples[NUM_UNITAI_TYPES];
	static BridgedProfileSample kNotReady = { "unit update: group not ready to move" };
	static std::map<long long, std::pair<int, int> > aLastIdle;	// unit -> the game turn and plot of its last idle stay

	CvUnit* pHeadUnit = pGroup->getHeadUnit();

	if (!pGroup->AI_isControlled() || (pHeadUnit == NULL) || !(pGroup->readyToMove() || pGroup->isForceUpdate()))
	{
		const unsigned long long uiStart = bridgedProfileTicks();
		const bool bResult = pGroup->AI_updateGroup();
		bridgedProfileAdd(&kNotReady, bridgedProfileTicks() - uiStart);
		return bResult;
	}

	const PlayerTypes eOwner = pGroup->getOwnerINLINE();
	const CvTeam& kTeam = GET_TEAM(pGroup->getTeam());
	const int iState = kTeam.getPeaceState();
	const CvPlot* pPlot = pGroup->plot();
	const int iUnit = pHeadUnit->getID();
	const UnitAITypes eUnitAI = pHeadUnit->AI_getUnitAIType();
	const int iMoves = pHeadUnit->getMoves();
	const int iDamage = pHeadUnit->getDamage();
	const bool bMadeAttack = pHeadUnit->isMadeAttack();
	const int iHostile = (GC.getMapINLINE().isTeamAttackerNear(pPlot, 4, kTeam.getEnemyTeams(), false) ? 1 : 0);
	const int iGameTurn = GC.getGameINLINE().getGameTurn();
	const int iPlot = GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());
	const long long iKey = (((long long)eOwner) << 32) | (unsigned int)iUnit;

	const unsigned long long uiStart = bridgedProfileTicks();
	const bool bResult = pGroup->AI_updateGroup();	// pGroup may not exist after this
	const unsigned long long uiTicks = bridgedProfileTicks() - uiStart;

	pHeadUnit = GET_PLAYER(eOwner).getUnit(iUnit);

	int iOutcome;

	if ((pHeadUnit == NULL) || pHeadUnit->isDelayedDeath())
	{
		iOutcome = OUTCOME_GONE;
	}
	else if (pHeadUnit->plot() != pPlot)
	{
		iOutcome = OUTCOME_MOVED;
	}
	else if (pHeadUnit->getGroup()->getLengthMissionQueue() > 0)
	{
		iOutcome = OUTCOME_WORKING;
	}
	else if ((pHeadUnit->getMoves() != iMoves) || (pHeadUnit->getDamage() != iDamage) || (pHeadUnit->isMadeAttack() != bMadeAttack))
	{
		iOutcome = OUTCOME_ACTED;
	}
	else
	{
		std::map<long long, std::pair<int, int> >::iterator it = aLastIdle.find(iKey);

		if ((it != aLastIdle.end()) && (it->second.first == iGameTurn))
		{
			// a second call for the unit in the same turn: leave it as it was first judged
			iOutcome = OUTCOME_IDLE_NEW;
		}
		else
		{
			iOutcome = (((it != aLastIdle.end()) && (it->second.first == (iGameTurn - 1)) && (it->second.second == iPlot)) ? OUTCOME_IDLE_REPEAT : OUTCOME_IDLE_NEW);
			aLastIdle[iKey] = std::make_pair(iGameTurn, iPlot);
		}
	}

	if ((iOutcome != OUTCOME_IDLE_NEW) && (iOutcome != OUTCOME_IDLE_REPEAT))
	{
		aLastIdle.erase(iKey);
	}

	BridgedProfileSample& kSample = aSamples[iState][iHostile][iOutcome];

	if (!kSample.bRegistered)
	{
		char szName[64];
		_snprintf(szName, sizeof(szName) - 1, "unit %s, %s: %s", aszState[iState], ((iHostile != 0) ? "enemy near" : "quiet"), aszOutcome[iOutcome]);
		szName[sizeof(szName) - 1] = '\0';
		kSample.szName = szName;
		bridgedProfileRegister(&kSample);
	}

	bridgedProfileAdd(&kSample, uiTicks);

	// the repeated idle stays with nothing near, by the kind of unit, for every team but the background ones
	if ((iOutcome == OUTCOME_IDLE_REPEAT) && (iHostile == 0) && (iState != PEACE_STATE_BACKGROUND) && (eUnitAI >= 0) && (eUnitAI < NUM_UNITAI_TYPES))
	{
		BridgedProfileSample& kIdleSample = aIdleSamples[eUnitAI];

		if (!kIdleSample.bRegistered)
		{
			char szName[64];
			_snprintf(szName, sizeof(szName) - 1, "idle as last turn, quiet: %s", GC.getUnitAIInfo(eUnitAI).getType());
			szName[sizeof(szName) - 1] = '\0';
			kIdleSample.szName = szName;
			bridgedProfileRegister(&kIdleSample);
		}

		bridgedProfileAdd(&kIdleSample, uiTicks);
	}

	return bResult;
}
#endif


bool CvSelectionGroupAI::AI_update()
{
	SHADOW_EFFECT_VALUE(SHADOW_NESTED, false);	// see CvShadow.h
	// see CvUnitAI::AI_isIdleKept(): a group that stays idle, turn after turn, keeps that
	CvUnit* pHeadUnit = getHeadUnit();
	const bool bJudge = (CvUnitAI::AI_idleUnitRules() && (pHeadUnit != NULL) && AI_isControlled() && !isHuman() && !GET_PLAYER(getOwnerINLINE()).isBarbarian()
		&& !GET_PLAYER(getOwnerINLINE()).isMinorCiv() && (readyToMove() || isForceUpdate()));

	if (bJudge && static_cast<CvUnitAI*>(pHeadUnit)->AI_isIdleKept())
	{
#ifdef BRIDGED_PROFILE
		static BridgedProfileSample kKeptSample = { "unit idle kept: group turns skipped" };
		bridgedProfileAdd(&kKeptSample, 0);
#endif
		static_cast<CvUnitAI*>(pHeadUnit)->AI_noteIdleKept();

		// The group keeps what its last decision left it doing: fortified or asleep, it stays
		// so (a forced update would have woken it for the unit to decide it again); awake, it
		// skips its turn, as an idle decision does.
		setForceUpdate(false);
		if (readyToMove())
		{
			pushMission(MISSION_SKIP);
		}
		return false;
	}

	const PlayerTypes eOwner = getOwnerINLINE();
	const int iHeadID = ((pHeadUnit != NULL) ? pHeadUnit->getID() : -1);
	const CvPlot* pPlot = plot();
	const int iMoves = ((pHeadUnit != NULL) ? pHeadUnit->getMoves() : 0);
	const int iDamage = ((pHeadUnit != NULL) ? pHeadUnit->getDamage() : 0);
	const bool bMadeAttack = ((pHeadUnit != NULL) && pHeadUnit->isMadeAttack());

#ifdef BRIDGED_PROFILE
	const bool bResult = peaceProbeUpdate(this);	// this group may not exist after this
#else
	const bool bResult = AI_updateGroup();
#endif

	if (bJudge)
	{
		CvUnit* pAfter = GET_PLAYER(eOwner).getUnit(iHeadID);

		if ((pAfter != NULL) && !pAfter->isDelayedDeath())
		{
			const bool bIdle = ((pAfter->plot() == pPlot) && (pAfter->getGroup()->getLengthMissionQueue() == 0) && (pAfter->getMoves() == iMoves)
				&& (pAfter->getDamage() == iDamage) && (pAfter->isMadeAttack() == bMadeAttack) && (pAfter->getGroup()->getHeadUnit() == pAfter));
			static_cast<CvUnitAI*>(pAfter)->AI_noteDecision(bIdle);
		}
	}

	return bResult;
}


// see CvShadow.h
int CvShadow::g_iMode = CvShadow::MODE_OFF;
int CvShadow::g_iDepth = 0;
ShadowResult CvShadow::g_kResult;
ShadowMission CvShadow::g_kMission;

static void shadowPutBack();

void CvShadow::begin(int iMode)
{
	g_iMode = iMode;
	g_iDepth = 0;
	g_kResult.iEffects = 0;
	g_kResult.eFirst = -1;
	g_kResult.uiKinds = 0;
	g_kResult.uiCacheSites = 0;
}

void CvShadow::end(ShadowResult* pResult)
{
	if (pResult != NULL)
	{
		*pResult = g_kResult;
	}
	if (g_iMode == MODE_SHADOW)
	{
		shadowPutBack();
	}
	g_iMode = MODE_OFF;
	g_iDepth = 0;
}

bool CvShadow::enter(int eKind)
{
	// in a shadow decision every effect is the decision's own; in a recorded one, those not inside another
	if ((g_iMode == MODE_SHADOW) || (g_iDepth == 0))
	{
		g_kResult.uiKinds |= (1U << eKind);

		// a draw from the game's stream is noted but is not one of the things the decision does
		if (eKind != SHADOW_RANDOM)
		{
			if (g_kResult.iEffects == 0)
			{
				g_kResult.eFirst = eKind;
				if (eKind == SHADOW_MISSION)
				{
					g_kResult.kMission = g_kMission;
				}
			}
			g_kResult.iEffects++;
		}
	}

	if (g_iMode == MODE_SHADOW)
	{
		return true;
	}

	g_iDepth++;
	return false;
}

bool CvShadow::note(int eKind)
{
	if ((g_iMode == MODE_SHADOW) || (g_iDepth == 0))
	{
		g_kResult.uiKinds |= (1U << eKind);
	}
	return (g_iMode == MODE_SHADOW);
}

void CvShadow::cache(int iSite)
{
	if ((g_iMode == MODE_SHADOW) || (g_iDepth == 0))
	{
		g_kResult.uiKinds |= (1U << SHADOW_CACHE);
		g_kResult.uiCacheSites |= (1U << iSite);
	}
}

// what a shadow decision has set aside, to be put back when it ends: see CvShadow::cache()
struct ShadowKept
{
	void* pMemory;
	unsigned int uiBytes;
	unsigned int uiAt;		// where the bytes are in s_acShadowKept
};
static std::vector<ShadowKept> s_aShadowKept;
static std::vector<char> s_acShadowKept;
static std::vector<std::pair<std::vector<int>*, std::vector<int> > > s_aShadowKeptInts;

void CvShadow::keep(const void* pMemory, unsigned int uiBytes)
{
	ShadowKept kKept;
	kKept.pMemory = const_cast<void*>(pMemory);
	kKept.uiBytes = uiBytes;
	kKept.uiAt = (unsigned int)s_acShadowKept.size();
	s_acShadowKept.resize(s_acShadowKept.size() + uiBytes);
	memcpy(&s_acShadowKept[kKept.uiAt], pMemory, uiBytes);
	s_aShadowKept.push_back(kKept);
}

void CvShadow::keepInts(const std::vector<int>* paiInts)
{
	s_aShadowKeptInts.push_back(std::make_pair(const_cast<std::vector<int>*>(paiInts), *paiInts));
}

static void shadowPutBack()
{
	// the last set aside first, so that a value set aside twice ends as it began
	for (size_t i = s_aShadowKept.size(); i > 0; i--)
	{
		const ShadowKept& kKept = s_aShadowKept[i - 1];
		memcpy(kKept.pMemory, &s_acShadowKept[kKept.uiAt], kKept.uiBytes);
	}
	for (size_t i = s_aShadowKeptInts.size(); i > 0; i--)
	{
		*(s_aShadowKeptInts[i - 1].first) = s_aShadowKeptInts[i - 1].second;
	}
	s_aShadowKept.clear();
	s_acShadowKept.clear();
	s_aShadowKeptInts.clear();
}

#ifdef BRIDGED_PROFILE
// SHADOW_TEST: see CvShadow.h
static bool isShadowTest()
{
	static int iTest = -1;
	if (iTest == -1)
	{
		iTest = ((GC.getDefineINT("SHADOW_TEST") != 0) ? 1 : 0);
	}
	return (iTest != 0);
}

// what a shadow decision of this player's unit must leave as it was
static unsigned int shadowFingerprint(PlayerTypes ePlayer)
{
	const CvPlayer& kPlayer = GET_PLAYER(ePlayer);
	unsigned int uiHash = 17;
	int iLoop;

#define SHADOW_MIX(value) uiHash = ((uiHash * 1000003U) ^ (unsigned int)(value))
	SHADOW_MIX(kPlayer.getGold());
	SHADOW_MIX(kPlayer.getNumUnits());
	SHADOW_MIX(kPlayer.getNumSelectionGroups());
	SHADOW_MIX(GC.getGameINLINE().getSorenRand().getSeed());

	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		SHADOW_MIX(pLoopUnit->getID());
		SHADOW_MIX((pLoopUnit->getX_INLINE() << 16) ^ pLoopUnit->getY_INLINE());
		SHADOW_MIX(pLoopUnit->getDamage());
		SHADOW_MIX(pLoopUnit->getMoves());
		SHADOW_MIX(pLoopUnit->getGroupID());
		SHADOW_MIX(pLoopUnit->AI_getUnitAIType());
		SHADOW_MIX(pLoopUnit->getLevel());
		SHADOW_MIX(pLoopUnit->getExperience());
		SHADOW_MIX(pLoopUnit->getFortifyTurns());
		SHADOW_MIX(pLoopUnit->isMadeAttack() ? 1 : 0);
		SHADOW_MIX((pLoopUnit->getTransportUnit() != NULL) ? pLoopUnit->getTransportUnit()->getID() : -1);
	}

	for (CvSelectionGroup* pLoopGroup = kPlayer.firstSelectionGroup(&iLoop); pLoopGroup != NULL; pLoopGroup = kPlayer.nextSelectionGroup(&iLoop))
	{
		SHADOW_MIX(pLoopGroup->getID());
		SHADOW_MIX(pLoopGroup->getActivityType());
		SHADOW_MIX(pLoopGroup->getAutomateType());
		SHADOW_MIX(pLoopGroup->AI_getMissionAIType());
		SHADOW_MIX(pLoopGroup->getLengthMissionQueue());
		SHADOW_MIX(pLoopGroup->getNumUnits());
		SHADOW_MIX(pLoopGroup->isForceUpdate() ? 1 : 0);
	}
#undef SHADOW_MIX

	return uiHash;
}

// SHADOW_TEST_MEMORY (with SHADOW_TEST_LIMIT): the bytes of every player, team, city, unit,
// group and plot object, and of the game and the map, before the last decision run in the
// shadow and after it. What differs is written to the shadow log: something a shadow
// decision writes that it should not.
struct ShadowMemObject
{
	const char* szType;
	int iOwner;
	int iID;
	const char* pMemory;
	unsigned int uiBytes;
	unsigned int uiAt;
};

static void shadowMemoryAdd(std::vector<ShadowMemObject>& aObjects, std::vector<char>& acBytes, const char* szType, int iOwner, int iID, const void* pMemory, unsigned int uiBytes)
{
	ShadowMemObject kObject;
	kObject.szType = szType;
	kObject.iOwner = iOwner;
	kObject.iID = iID;
	kObject.pMemory = (const char*)pMemory;
	kObject.uiBytes = uiBytes;
	kObject.uiAt = (unsigned int)acBytes.size();
	acBytes.resize(acBytes.size() + uiBytes);
	memcpy(&acBytes[kObject.uiAt], pMemory, uiBytes);
	aObjects.push_back(kObject);
}

static void shadowMemoryTake(std::vector<ShadowMemObject>& aObjects, std::vector<char>& acBytes)
{
	int iLoop;

	shadowMemoryAdd(aObjects, acBytes, "game", -1, 0, &GC.getGameINLINE(), sizeof(CvGameAI));
	shadowMemoryAdd(aObjects, acBytes, "map", -1, 0, &GC.getMapINLINE(), sizeof(CvMap));

	for (int iI = 0; iI < MAX_TEAMS; iI++)
	{
		shadowMemoryAdd(aObjects, acBytes, "team", iI, iI, &GET_TEAM((TeamTypes)iI), sizeof(CvTeamAI));
	}

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iI);
		shadowMemoryAdd(aObjects, acBytes, "player", iI, iI, &kPlayer, sizeof(CvPlayerAI));

		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			shadowMemoryAdd(aObjects, acBytes, "city", iI, pLoopCity->getID(), pLoopCity, sizeof(CvCityAI));
		}
		for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
		{
			shadowMemoryAdd(aObjects, acBytes, "unit", iI, pLoopUnit->getID(), pLoopUnit, sizeof(CvUnitAI));
		}
		for (CvSelectionGroup* pLoopGroup = kPlayer.firstSelectionGroup(&iLoop); pLoopGroup != NULL; pLoopGroup = kPlayer.nextSelectionGroup(&iLoop))
		{
			shadowMemoryAdd(aObjects, acBytes, "group", iI, pLoopGroup->getID(), pLoopGroup, sizeof(CvSelectionGroupAI));
		}
	}

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		shadowMemoryAdd(aObjects, acBytes, "plot", -1, iI, GC.getMapINLINE().plotByIndexINLINE(iI), sizeof(CvPlot));
	}
}

static void shadowMemoryCompare(const std::vector<ShadowMemObject>& aObjects, const std::vector<char>& acBytes, FILE* pFile)
{
	int iLines = 0;

	for (size_t i = 0; (i < aObjects.size()) && (iLines < 60); i++)
	{
		const ShadowMemObject& kObject = aObjects[i];

		if (memcmp(kObject.pMemory, &acBytes[kObject.uiAt], kObject.uiBytes) != 0)
		{
			int iWords = 0;
			for (unsigned int uiOffset = 0; (uiOffset + 4 <= kObject.uiBytes) && (iWords < 8); uiOffset += 4)
			{
				int iOld;
				int iNew;
				memcpy(&iOld, &acBytes[kObject.uiAt + uiOffset], 4);
				memcpy(&iNew, kObject.pMemory + uiOffset, 4);
				if (iOld != iNew)
				{
					fprintf(pFile, "MEMORY %s owner %d id %d size %u offset %u: %d -> %d\n", kObject.szType, kObject.iOwner, kObject.iID, kObject.uiBytes, uiOffset, iOld, iNew);
					iWords++;
					iLines++;
				}
			}
		}
	}
	fprintf(pFile, "MEMORY compared %u objects\n", (unsigned int)aObjects.size());
}

static void shadowRow(BridgedProfileSample& kSample, const char* szName, int iNumber, unsigned long long uiTicks)
{
	if (!kSample.bRegistered)
	{
		static char szBuffer[64];
		if (iNumber >= 0)
		{
			_snprintf(szBuffer, sizeof(szBuffer) - 1, szName, iNumber);
		}
		else
		{
			_snprintf(szBuffer, sizeof(szBuffer) - 1, "%s", szName);
		}
		szBuffer[sizeof(szBuffer) - 1] = 0;
		kSample.szName = szBuffer;
	}
	bridgedProfileAdd(&kSample, uiTicks);
}

// The decision in the shadow, then for real, and how the two compare. The times in the rows
// are those of the shadow decisions: deciding without acting.
static bool shadowTestUpdate(CvSelectionGroupAI* pGroup, CvUnit* pHeadUnit)
{
	if (CvShadow::g_iMode != CvShadow::MODE_OFF)
	{
		return pHeadUnit->AI_update();	// a decision inside a recorded one
	}

	// SHADOW_TEST_FROM and SHADOW_TEST_TO: only the decisions of units with a unit AI type in this range
	static int iFromAI = -1;
	static int iToAI = -1;
	if (iFromAI == -1)
	{
		iFromAI = std::max(0, GC.getDefineINT("SHADOW_TEST_FROM"));
		iToAI = ((GC.getDefineINT("SHADOW_TEST_TO") > 0) ? GC.getDefineINT("SHADOW_TEST_TO") : 63);
	}
	if ((pHeadUnit->AI_getUnitAIType() < iFromAI) || (pHeadUnit->AI_getUnitAIType() > iToAI))
	{
		return pHeadUnit->AI_update();
	}

	// SHADOW_TEST_LIMIT: only so many decisions are run in the shadow, to find the one that
	// changes the game. SHADOW_TEST_CHECKSUM: the game's own checksum is compared as well.
	static int iLimit = -2;
	static int iChecksum = 0;
	static int iShadowed = 0;
	if (iLimit == -2)
	{
		iLimit = ((GC.getDefineINT("SHADOW_TEST_LIMIT") > 0) ? GC.getDefineINT("SHADOW_TEST_LIMIT") : -1);
		iChecksum = GC.getDefineINT("SHADOW_TEST_CHECKSUM");
	}
	if ((iLimit >= 0) && (iShadowed >= iLimit))
	{
		return pHeadUnit->AI_update();
	}
	iShadowed++;
	const int iLogX = pHeadUnit->getX_INLINE();
	const int iLogY = pHeadUnit->getY_INLINE();
	const int iLogUnit = pHeadUnit->getUnitType();
	const int iLogID = pHeadUnit->getID();
	const unsigned int uiChecksumBefore = ((iChecksum != 0) ? (unsigned int)GC.getGameINLINE().calculateSyncChecksum() : 0);

	enum { SHADOW_OK_MISSION, SHADOW_OK_NOTHING, SHADOW_PART, SHADOW_NEEDS_RANDOM, SHADOW_NEEDS_EXE, SHADOW_NEEDS_CACHE, SHADOW_OTHER_FIRST, SHADOW_BAD_MISSION, SHADOW_BAD_EFFECTS, NUM_SHADOW_CLASSES };
	static const char* const aszClass[NUM_SHADOW_CLASSES] = {
		"shadow ok: one mission, the same", "shadow ok: nothing done, either way", "shadow part: same first mission, more follows",
		"shadow no: draws from the game's random stream", "shadow no: asks one of the exe's pathfinders", "shadow no: asks for a value kept for the turn", "shadow no: first effect is not a mission",
		"shadow BAD: ANOTHER MISSION", "shadow BAD: OTHER EFFECTS" };
	static const char* const aszKind[NUM_SHADOW_EFFECTS] = {
		"shadow first effect: mission", "shadow first effect: orders", "shadow first effect: group", "shadow first effect: unit",
		"shadow first effect: action", "shadow first effect: player", "shadow first effect: random", "shadow first effect: nested decision",
		"shadow first effect: kept value", "shadow first effect: exe pathfinder" };
	static BridgedProfileSample aClass[NUM_SHADOW_CLASSES];
	static BridgedProfileSample aKind[NUM_SHADOW_EFFECTS];
	static BridgedProfileSample aAllByAI[64];
	static BridgedProfileSample aOkByAI[64];
	static BridgedProfileSample aChangedByAI[64];
	static BridgedProfileSample kAll = { "shadow: every decision, time deciding in the shadow" };

	const PlayerTypes eOwner = pHeadUnit->getOwnerINLINE();
	const int iUnitAI = std::max(0, std::min(63, (int)pHeadUnit->AI_getUnitAIType()));
	ShadowResult kShadow;
	ShadowResult kReal;

	static int iMemory = -1;
	if (iMemory == -1)
	{
		iMemory = ((GC.getDefineINT("SHADOW_TEST_MEMORY") != 0) ? 1 : 0);
	}
	std::vector<ShadowMemObject> aMemObjects;
	std::vector<char> acMemBytes;
	const bool bMemory = ((iMemory != 0) && (iShadowed == iLimit));
	if (bMemory)
	{
		shadowMemoryTake(aMemObjects, acMemBytes);
	}

	const unsigned int uiBefore = shadowFingerprint(eOwner);
	const unsigned long long uiStart = bridgedProfileTicks();
	CvShadow::begin(CvShadow::MODE_SHADOW);
	pHeadUnit->AI_update();
	CvShadow::end(&kShadow);
	const unsigned long long uiTicks = bridgedProfileTicks() - uiStart;

	if (bMemory)
	{
		const char* szLog = bridgedEnvPath("BRIDGED_PROFILE_LOG");
		if (szLog != NULL)
		{
			char szPath[1024];
			_snprintf(szPath, sizeof(szPath) - 1, "%s.shadow.txt", szLog);
			szPath[sizeof(szPath) - 1] = 0;
			FILE* pFile = fopen(szPath, "a");
			if (pFile != NULL)
			{
				shadowMemoryCompare(aMemObjects, acMemBytes, pFile);
				fclose(pFile);
			}
		}
	}

	if (shadowFingerprint(eOwner) != uiBefore)
	{
		shadowRow(aChangedByAI[iUnitAI], "shadow BAD: GAME CHANGED, unit AI %d", iUnitAI, uiTicks);
	}
	if ((iChecksum != 0) && ((unsigned int)GC.getGameINLINE().calculateSyncChecksum() != uiChecksumBefore))
	{
		static BridgedProfileSample aChecksumByAI[64];
		shadowRow(aChecksumByAI[iUnitAI], "shadow BAD: CHECKSUM CHANGED, unit AI %d", iUnitAI, uiTicks);
	}
	pGroup->resetPath();

	CvShadow::begin(CvShadow::MODE_RECORD);
	const bool bResult = pHeadUnit->AI_update();	// the unit may not exist after this
	CvShadow::end(&kReal);

	if (iLimit >= 0)
	{
		// the decisions run in the shadow, one a line, beside the profile
		const char* szLog = bridgedEnvPath("BRIDGED_PROFILE_LOG");
		if (szLog != NULL)
		{
			char szPath[1024];
			_snprintf(szPath, sizeof(szPath) - 1, "%s.shadow.txt", szLog);
			szPath[sizeof(szPath) - 1] = 0;
			FILE* pFile = fopen(szPath, "a");
			if (pFile != NULL)
			{
				fprintf(pFile, "%d turn %d player %d unit %d type %s ai %d at %d,%d: effects %d first %d kinds %x sites %x real kinds %x sites %x mission %d %d %d flags %d missionAI %d\n", iShadowed,
					GC.getGameINLINE().getGameTurn(), (int)eOwner, iLogID, GC.getUnitInfo((UnitTypes)iLogUnit).getType(), iUnitAI, iLogX, iLogY,
					kShadow.iEffects, kShadow.eFirst, kShadow.uiKinds, kShadow.uiCacheSites, kReal.uiKinds, kReal.uiCacheSites, kShadow.kMission.eMission, kShadow.kMission.iData1, kShadow.kMission.iData2,
					kShadow.kMission.iFlags, kShadow.kMission.eMissionAI);
				fclose(pFile);
			}
		}
	}


	int iClass;
	if (((kShadow.uiKinds | kReal.uiKinds) & (1U << SHADOW_RANDOM)) != 0)
	{
		iClass = SHADOW_NEEDS_RANDOM;
	}
	else if (((kShadow.uiKinds | kReal.uiKinds) & (1U << SHADOW_EXE)) != 0)
	{
		iClass = SHADOW_NEEDS_EXE;
	}
	else if (((kShadow.uiKinds | kReal.uiKinds) & (1U << SHADOW_CACHE)) != 0)
	{
		iClass = SHADOW_NEEDS_CACHE;
	}
	else if ((kShadow.iEffects == 0) && (kReal.iEffects == 0))
	{
		iClass = SHADOW_OK_NOTHING;
	}
	else if ((kShadow.eFirst == SHADOW_MISSION) && (kReal.eFirst == SHADOW_MISSION))
	{
		iClass = (!(kShadow.kMission == kReal.kMission) ? SHADOW_BAD_MISSION : (((kShadow.iEffects == 1) && (kReal.iEffects == 1)) ? SHADOW_OK_MISSION : SHADOW_PART));
	}
	else if ((kShadow.eFirst == kReal.eFirst) && (kShadow.eFirst >= 0))
	{
		iClass = SHADOW_OTHER_FIRST;
		shadowRow(aKind[kShadow.eFirst], aszKind[kShadow.eFirst], -1, uiTicks);
	}
	else
	{
		iClass = SHADOW_BAD_EFFECTS;
	}

	bridgedProfileAdd(&kAll, uiTicks);
	shadowRow(aClass[iClass], aszClass[iClass], -1, uiTicks);
	shadowRow(aAllByAI[iUnitAI], "shadow by unit AI %d: all", iUnitAI, uiTicks);
	if ((iClass == SHADOW_OK_MISSION) || (iClass == SHADOW_OK_NOTHING))
	{
		shadowRow(aOkByAI[iUnitAI], "shadow by unit AI %d: ok", iUnitAI, uiTicks);
	}

	return bResult;
}
#endif

bool CvSelectionGroupAI::AI_updateGroup()
{
	CLLNode<IDInfo>* pEntityNode;
	CvUnit* pLoopUnit;
	bool bDead;
	bool bFollow;

	PROFILE("CvSelectionGroupAI::AI_update");

	FAssert(getOwnerINLINE() != NO_PLAYER);

	if (!AI_isControlled())
	{
		return false;
	}

	if (getNumUnits() == 0)
	{
		return false;
	}

	if (isForceUpdate())
	{
		clearMissionQueue(); // XXX ???
		setActivityType(ACTIVITY_AWAKE);
		setForceUpdate(false);

		// if we are in the middle of attacking with a stack, cancel it
		AI_cancelGroupAttack();
	}

	FAssert(!(GET_PLAYER(getOwnerINLINE()).isAutoMoves()));

	int iTempHack = 0; // XXX

	bDead = false;
	
	bool bFailedAlreadyFighting = false;
	while ((m_bGroupAttack && !bFailedAlreadyFighting) || readyToMove())
	{
		iTempHack++;
		if (iTempHack > 100)
		{
			FAssert(false);
			CvUnit* pHeadUnit = getHeadUnit();
			if (NULL != pHeadUnit)
			{
				if (GC.getLogging())
				{
					TCHAR szOut[1024];
					CvWString szTempString;
					getUnitAIString(szTempString, pHeadUnit->AI_getUnitAIType());
					sprintf(szOut, "Unit stuck in loop: %S(%S)[%d, %d] (%S)\n", pHeadUnit->getName().GetCString(), GET_PLAYER(pHeadUnit->getOwnerINLINE()).getName(),
						pHeadUnit->getX_INLINE(), pHeadUnit->getY_INLINE(), szTempString.GetCString());
					gDLL->messageControlLog(szOut);
				}
				
				pHeadUnit->finishMoves();
			}
			break;
		}

		// if we want to force the group to attack, force another attack
		if (m_bGroupAttack)
		{			
			m_bGroupAttack = false;

			groupAttack(m_iGroupAttackX, m_iGroupAttackY, MOVE_DIRECT_ATTACK, bFailedAlreadyFighting);
		}
		// else pick AI action
		else
		{
			CvUnit* pHeadUnit = getHeadUnit();

			if (pHeadUnit == NULL || pHeadUnit->isDelayedDeath())
			{
				break;
			}

			resetPath();

#ifdef BRIDGED_PROFILE
			if (isShadowTest() ? shadowTestUpdate(this, pHeadUnit) : pHeadUnit->AI_update())
#else
			if (pHeadUnit->AI_update())
#endif
			{
				// AI_update returns true when we should abort the loop and wait until next slice
				break;
			}
		}

		if (doDelayedDeath())
		{
			bDead = true;
			break;
		}

		// if no longer group attacking, and force separate is true, then bail, decide what to do after group is split up
		// (UnitAI of head unit may have changed)
		if (!m_bGroupAttack && AI_isForceSeparate())
		{
			AI_separate();	// pointers could become invalid...
			return true;
		}
	}

	if (!bDead)
	{
		if (!isHuman())
		{
			bFollow = false;

			// if we not group attacking, then check for follow action
			if (!m_bGroupAttack)
			{
				pEntityNode = headUnitNode();

				while ((pEntityNode != NULL) && readyToMove(true))
				{
					pLoopUnit = ::getUnit(pEntityNode->m_data);
					pEntityNode = nextUnitNode(pEntityNode);

					if (pLoopUnit->canMove())
					{
						resetPath();

						if (pLoopUnit->AI_follow())
						{
							bFollow = true;
							break;
						}
					}
				}
			}

			if (doDelayedDeath())
			{
				bDead = true;
			}

			if (!bDead)
			{
				if (!bFollow && readyToMove(true))
				{
					pushMission(MISSION_SKIP);
				}
			}
		}
	}

	if (bDead)
	{
		return true;
	}

	return (isBusy() || isCargoBusy());
}


// Returns attack odds out of 100 (the higher, the better...)
int CvSelectionGroupAI::AI_attackOdds(const CvPlot* pPlot, bool bPotentialEnemy) const
{
	CvUnit* pAttacker;

	FAssert(getOwnerINLINE() != NO_PLAYER);

	if (pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), NULL, !bPotentialEnemy, bPotentialEnemy) == NULL)
	{
		return 100;
	}
	
	int iOdds = 0;
	pAttacker = AI_getBestGroupAttacker(pPlot, bPotentialEnemy, iOdds);

	if (pAttacker == NULL)
	{
		return 0;
	}

	return iOdds;
}


CvUnit* CvSelectionGroupAI::AI_getBestGroupAttacker(const CvPlot* pPlot, bool bPotentialEnemy, int& iUnitOdds, bool bForce, bool bNoBlitz) const
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iPossibleTargets;
	int iValue;
	int iBestValue;
	int iOdds;
	int iBestOdds;

	iBestValue = 0;
	iBestOdds = 0;
	pBestUnit = NULL;

	pUnitNode = headUnitNode();

	bool bIsHuman = (pUnitNode != NULL) ? GET_PLAYER(::getUnit(pUnitNode->m_data)->getOwnerINLINE()).isHuman() : true;
			
	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = nextUnitNode(pUnitNode);

		if (!pLoopUnit->isDead())
		{
			bool bCanAttack = false;
			if (pLoopUnit->getDomainType() == DOMAIN_AIR)
			{
				bCanAttack = pLoopUnit->canAirAttack();
			}
			else
			{
				bCanAttack = pLoopUnit->canAttack();

				if (bCanAttack && bNoBlitz && pLoopUnit->isBlitz() && pLoopUnit->isMadeAttack())
				{
					bCanAttack = false;
				}
			}

			if (bCanAttack)
			{
				if (bForce || pLoopUnit->canMove())
				{
					if (bForce || pLoopUnit->canMoveInto(pPlot, /*bAttack*/ true, /*bDeclareWar*/ bPotentialEnemy))
					{
						iOdds = pLoopUnit->AI_attackOdds(pPlot, bPotentialEnemy);
						
						iValue = iOdds;
						FAssertMsg(iValue > 0, "iValue is expected to be greater than 0");

						if (pLoopUnit->collateralDamage() > 0)
						{
							iPossibleTargets = std::min((pPlot->getNumVisibleEnemyDefenders(pLoopUnit) - 1), pLoopUnit->collateralDamageMaxUnits());

							if (iPossibleTargets > 0)
							{
								iValue *= (100 + ((pLoopUnit->collateralDamage() * iPossibleTargets) / 5));
								iValue /= 100;
							}
						}

						// if non-human, prefer the last unit that has the best value (so as to avoid splitting the group)
						if (iValue > iBestValue || (!bIsHuman && iValue > 0 && iValue == iBestValue))
						{
							iBestValue = iValue;
							iBestOdds = iOdds;
							pBestUnit = pLoopUnit;
						}
					}
				}
			}
		}
	}
	
	iUnitOdds = iBestOdds;
	return pBestUnit;
}

CvUnit* CvSelectionGroupAI::AI_getBestGroupSacrifice(const CvPlot* pPlot, bool bPotentialEnemy, bool bForce, bool bNoBlitz) const
{
	int iBestValue = 0;
	CvUnit* pBestUnit = NULL;

	CLLNode<IDInfo>* pUnitNode = headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = nextUnitNode(pUnitNode);

		if (!pLoopUnit->isDead())
		{
			bool bCanAttack = false;
			if (pLoopUnit->getDomainType() == DOMAIN_AIR)
			{
				bCanAttack = pLoopUnit->canAirAttack();
			}
			else
			{
				bCanAttack = pLoopUnit->canAttack();

				if (bCanAttack && bNoBlitz && pLoopUnit->isBlitz() && pLoopUnit->isMadeAttack())
				{
					bCanAttack = false;
				}
			}

			if (bCanAttack)
			{
				if (bForce || pLoopUnit->canMove())
				{
					if (bForce || pLoopUnit->canMoveInto(pPlot, true))
					{
                        int iValue = pLoopUnit->AI_sacrificeValue(pPlot);
						FAssertMsg(iValue > 0, "iValue is expected to be greater than 0");

						// we want to pick the last unit of highest value, so pick the last unit with a good value
						if (iValue >= iBestValue)
						{
							iBestValue = iValue;
							pBestUnit = pLoopUnit;
						}
					}
				}
			}
		}
	}

	return pBestUnit;
}

// Returns ratio of strengths of stacks times 100
// (so 100 is even ratio, numbers over 100 mean this group is more powerful than the stack on a plot)
int CvSelectionGroupAI::AI_compareStacks(const CvPlot* pPlot, bool bPotentialEnemy, bool bCheckCanAttack, bool bCheckCanMove) const
{
	FAssert(pPlot != NULL);

	int	compareRatio;
	DomainTypes eDomainType = getDomainType();

	// if not aircraft, then choose based on the plot, not the head unit (mainly for transport carried units)
	if (eDomainType != DOMAIN_AIR)
	{
		if (pPlot->isWater())
			eDomainType = DOMAIN_SEA;
		else
			eDomainType = DOMAIN_LAND;

	}

	compareRatio = AI_sumStrength(pPlot, eDomainType, bCheckCanAttack, bCheckCanMove);
	compareRatio *= 100;

	PlayerTypes eOwner = getOwnerINLINE();
	if (eOwner == NO_PLAYER)
	{
		eOwner = getHeadOwner();
	}
	FAssert(eOwner != NO_PLAYER);
	
	int defenderSum = pPlot->AI_sumStrength(NO_PLAYER, getOwnerINLINE(), eDomainType, true, !bPotentialEnemy, bPotentialEnemy);
	compareRatio /= std::max(1, defenderSum);

	return compareRatio;
}

int CvSelectionGroupAI::AI_sumStrength(const CvPlot* pAttackedPlot, DomainTypes eDomainType, bool bCheckCanAttack, bool bCheckCanMove) const
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	int	strSum = 0;

	pUnitNode = headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = nextUnitNode(pUnitNode);

		if (!pLoopUnit->isDead())
		{
			bool bCanAttack = false;
			if (pLoopUnit->getDomainType() == DOMAIN_AIR)
				bCanAttack = pLoopUnit->canAirAttack();
			else
				bCanAttack = pLoopUnit->canAttack();

			if (!bCheckCanAttack || bCanAttack)
			{
				if (!bCheckCanMove || pLoopUnit->canMove())
					if (!bCheckCanMove || pAttackedPlot == NULL || pLoopUnit->canMoveInto(pAttackedPlot, /*bAttack*/ true, /*bDeclareWar*/ true))
						if (eDomainType == NO_DOMAIN || pLoopUnit->getDomainType() == eDomainType)
							strSum += pLoopUnit->currEffectiveStr(pAttackedPlot, pLoopUnit);
			}
		}
	}

	return strSum;
}

void CvSelectionGroupAI::AI_queueGroupAttack(int iX, int iY)
{
	SHADOW_EFFECT(SHADOW_ORDERS);	// see CvShadow.h
	m_bGroupAttack = true;

	m_iGroupAttackX = iX;
	m_iGroupAttackY = iY;
}

inline void CvSelectionGroupAI::AI_cancelGroupAttack()
{
	m_bGroupAttack = false;
}

inline bool CvSelectionGroupAI::AI_isGroupAttack()
{
	return m_bGroupAttack;
}

bool CvSelectionGroupAI::AI_isControlled()
{
	return (!isHuman() || isAutomated());
}


bool CvSelectionGroupAI::AI_isDeclareWar(const CvPlot* pPlot)
{
	FAssert(getHeadUnit() != NULL);

	if (isHuman())
	{
		return false;
	}
	else
	{
		bool bLimitedWar = false;
		if (pPlot != NULL)
		{
			TeamTypes ePlotTeam = pPlot->getTeam();
			if (ePlotTeam != NO_TEAM)
			{
				WarPlanTypes eWarplan = GET_TEAM(getTeam()).AI_getWarPlan(ePlotTeam);
				if (eWarplan == WARPLAN_LIMITED)
				{
					bLimitedWar = true;
				}
			}
		}

		CvUnit* pHeadUnit = getHeadUnit();

		if (pHeadUnit != NULL)
		{
			switch (pHeadUnit->AI_getUnitAIType())
			{
			case UNITAI_UNKNOWN:
			case UNITAI_ANIMAL:
			case UNITAI_SETTLE:
			case UNITAI_WORKER:
				break;
			case UNITAI_ATTACK_CITY:
			case UNITAI_ATTACK_CITY_LEMMING:
				return true;
				break;

			case UNITAI_ATTACK:
			case UNITAI_COLLATERAL:
			case UNITAI_PILLAGE:
				if (bLimitedWar)
				{
					return true;
				}
				break;
				
			case UNITAI_PARADROP:
			case UNITAI_RESERVE:
			case UNITAI_COUNTER:
			case UNITAI_CITY_DEFENSE:
			case UNITAI_CITY_COUNTER:
			case UNITAI_CITY_SPECIAL:
			case UNITAI_EXPLORE:
			case UNITAI_MISSIONARY:
			case UNITAI_PROPHET:
			case UNITAI_ARTIST:
			case UNITAI_SCIENTIST:
			case UNITAI_GENERAL:
			case UNITAI_MERCHANT:
			case UNITAI_ENGINEER:
			case UNITAI_SPY:
			case UNITAI_ICBM:
			case UNITAI_WORKER_SEA:
				break;

			case UNITAI_ATTACK_SEA:
			case UNITAI_RESERVE_SEA:
			case UNITAI_ESCORT_SEA:
				if (bLimitedWar)
				{
					return true;
				}
				break;
			case UNITAI_EXPLORE_SEA:
				break;

			case UNITAI_ASSAULT_SEA:
				if (hasCargo())
				{
					return true;
				}
				break;

			case UNITAI_SETTLER_SEA:
			case UNITAI_MISSIONARY_SEA:
			case UNITAI_SPY_SEA:
			case UNITAI_CARRIER_SEA:
			case UNITAI_MISSILE_CARRIER_SEA:
			case UNITAI_PIRATE_SEA:
			case UNITAI_ATTACK_AIR:
			case UNITAI_DEFENSE_AIR:
			case UNITAI_CARRIER_AIR:
			case UNITAI_MISSILE_AIR:
				break;

			default:
				FAssert(false);
				break;
			}
		}
	}

	return false;
}


CvPlot* CvSelectionGroupAI::AI_getMissionAIPlot()
{
	return GC.getMapINLINE().plotSorenINLINE(m_iMissionAIX, m_iMissionAIY);
}


bool CvSelectionGroupAI::AI_isForceSeparate()
{
	return m_bForceSeparate;
}


void CvSelectionGroupAI::AI_makeForceSeparate()
{
	SHADOW_EFFECT(SHADOW_ORDERS);	// see CvShadow.h
	m_bForceSeparate = true;
}


MissionAITypes CvSelectionGroupAI::AI_getMissionAIType()
{
	return m_eMissionAIType;
}


void CvSelectionGroupAI::AI_setMissionAI(MissionAITypes eNewMissionAI, CvPlot* pNewPlot, CvUnit* pNewUnit)
{
	SHADOW_EFFECT(SHADOW_ORDERS);	// see CvShadow.h
	// the owner keeps count of the groups heading for each plot: see CvPlayerAI::AI_plotTargetMissionAIs()
	if (getOwnerINLINE() != NO_PLAYER)
	{
		CvPlot* pOldPlot = AI_getMissionAIPlot();

		if (pOldPlot != pNewPlot)
		{
			if (pOldPlot != NULL)
			{
				GET_PLAYER(getOwnerINLINE()).AI_changeMissionTargetGroups(pOldPlot, -1);
			}

			if (pNewPlot != NULL)
			{
				GET_PLAYER(getOwnerINLINE()).AI_changeMissionTargetGroups(pNewPlot, 1);
			}
		}

		// and of the groups that have each unit as their mission's: see CvPlayerAI::AI_unitTargetMissionAIs()
		const IDInfo kNewUnit = ((pNewUnit != NULL) ? pNewUnit->getIDInfo() : IDInfo());

		if (!(m_missionAIUnit == kNewUnit))
		{
			if (m_missionAIUnit.iID != FFreeList::INVALID_INDEX)
			{
				GET_PLAYER(getOwnerINLINE()).AI_changeMissionUnitGroups(m_missionAIUnit, getID(), false);
			}

			if (kNewUnit.iID != FFreeList::INVALID_INDEX)
			{
				GET_PLAYER(getOwnerINLINE()).AI_changeMissionUnitGroups(kNewUnit, getID(), true);
			}
		}
	}

	m_eMissionAIType = eNewMissionAI;

	if (pNewPlot != NULL)
	{
		m_iMissionAIX = pNewPlot->getX_INLINE();
		m_iMissionAIY = pNewPlot->getY_INLINE();
	}
	else
	{
		m_iMissionAIX = INVALID_PLOT_COORD;
		m_iMissionAIY = INVALID_PLOT_COORD;
	}

	if (pNewUnit != NULL)
	{
		m_missionAIUnit = pNewUnit->getIDInfo();
	}
	else
	{
		m_missionAIUnit.reset();
	}
}


CvUnit* CvSelectionGroupAI::AI_getMissionAIUnit()
{
	return getUnit(m_missionAIUnit);
}

bool CvSelectionGroupAI::AI_isFull()
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;

	if (getNumUnits() > 0)
	{
		UnitAITypes eUnitAI = getHeadUnitAI();
		// do two passes, the first pass, we ignore units with speical cargo
		int iSpecialCargoCount = 0;
		int iCargoCount = 0;
		
		// first pass, count but ignore special cargo units
		pUnitNode = headUnitNode();

		while (pUnitNode != NULL)
		{
			pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = nextUnitNode(pUnitNode);
			if (pLoopUnit->AI_getUnitAIType() == eUnitAI)
			{
				if (pLoopUnit->cargoSpace() > 0)
				{
					iCargoCount++;
				}

				if (pLoopUnit->specialCargo() != NO_SPECIALUNIT)
				{
					iSpecialCargoCount++;
				}
				else if (!(pLoopUnit->isFull()))
				{
					return false;
				}
			}
		}
		
		// if every unit in the group has special cargo, then check those, otherwise, consider ourselves full
		if (iSpecialCargoCount >= iCargoCount)
		{
			pUnitNode = headUnitNode();
			while (pUnitNode != NULL)
			{
				pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = nextUnitNode(pUnitNode);
				
				if (pLoopUnit->AI_getUnitAIType() == eUnitAI)
				{
					if (!(pLoopUnit->isFull()))
					{
						return false;
					}
				}
			}
		}

		return true;
	}

	return false;	
}


CvUnit* CvSelectionGroupAI::AI_ejectBestDefender(CvPlot* pDefendPlot)
{
	CLLNode<IDInfo>* pEntityNode;
	CvUnit* pLoopUnit;

	pEntityNode = headUnitNode();
	
	CvUnit* pBestUnit = NULL;
	int iBestUnitValue = 0;

	while (pEntityNode != NULL)
	{
		pLoopUnit = ::getUnit(pEntityNode->m_data);
		pEntityNode = nextUnitNode(pEntityNode);
		
		if (!pLoopUnit->noDefensiveBonus())
		{
			int iValue = pLoopUnit->currEffectiveStr(pDefendPlot, NULL) * 100;
			
			if (pDefendPlot->isCity(true, getTeam()))
			{
				iValue *= 100 + pLoopUnit->cityDefenseModifier();
				iValue /= 100;
			}

			iValue *= 100;
			iValue /= (100 + pLoopUnit->cityAttackModifier() + pLoopUnit->getExtraCityAttackPercent());
			
			iValue /= 2 + pLoopUnit->getLevel();
			
			if (iValue > iBestUnitValue)
			{
				iBestUnitValue = iValue;
				pBestUnit = pLoopUnit;
			}
		}
	}
	
	if (NULL != pBestUnit && getNumUnits() > 1)
	{
		pBestUnit->joinGroup(NULL);
	}
	
	return pBestUnit;
}


// Protected Functions...

void CvSelectionGroupAI::read(FDataStreamBase* pStream)
{
	CvSelectionGroup::read(pStream);

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(&m_iMissionAIX);
	pStream->Read(&m_iMissionAIY);

	pStream->Read(&m_bForceSeparate);

	pStream->Read((int*)&m_eMissionAIType);

	pStream->Read((int*)&m_missionAIUnit.eOwner);
	pStream->Read(&m_missionAIUnit.iID);

	pStream->Read(&m_bGroupAttack);
	pStream->Read(&m_iGroupAttackX);
	pStream->Read(&m_iGroupAttackY);
}


void CvSelectionGroupAI::write(FDataStreamBase* pStream)
{
	CvSelectionGroup::write(pStream);

	uint uiFlag=0;
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(m_iMissionAIX);
	pStream->Write(m_iMissionAIY);

	pStream->Write(m_bForceSeparate);

	pStream->Write(m_eMissionAIType);

	pStream->Write(m_missionAIUnit.eOwner);
	pStream->Write(m_missionAIUnit.iID);

	pStream->Write(m_bGroupAttack);
	pStream->Write(m_iGroupAttackX);
	pStream->Write(m_iGroupAttackY);
}

// Private Functions...
