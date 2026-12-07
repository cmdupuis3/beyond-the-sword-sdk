// plotGroup.cpp

#include "CvGameCoreDLL.h"
#include "CvPlotGroup.h"
#include "CvPlot.h"
#include "CvGlobals.h"
#include "CvPlayerAI.h"
#include "CvMap.h"
#include "CvCity.h"
#include "CvDLLFAStarIFaceBase.h"
#include "FProfiler.h"
#include "CvGameCoreUtils.h"
#include <algorithm>
#include <map>
#include "ProbeLap.h"

//
// How many plots of the group can be reached from pStart along the group's own trade
// connections: what recalculatePlots() asked the exe's plot-group finder for (a flood
// with plotGroupValid() as the step test and countPlotGroup() counting closed nodes).
// The same flood, done here: each plot is counted once, the first time a step into it
// from a counted plot passes plotGroupValid()'s tests.
//
// PLOT_GROUP_VERIFY: a global define for profile builds. Set, the exe's flood runs as
// well and the counts that differ are counted.
//
namespace
{
	std::vector<int> s_aiFloodStamp;
	std::vector<int> s_aiListPlace;		// see CvPlotGroup::rebuildMissedPlots()
	std::vector<CvPlot*> s_apFloodQueue;
	int s_iFloodStamp = 0;

	int countConnectedPlots(CvPlot* pStart, PlayerTypes eOwner)
	{
		CvMap& kMap = GC.getMapINLINE();
		const TeamTypes eTeam = GET_PLAYER(eOwner).getTeam();
		const CvPlotGroup* pGroup = pStart->getPlotGroup(eOwner);

		if ((int)s_aiFloodStamp.size() != kMap.numPlotsINLINE())
		{
			s_aiFloodStamp.assign(kMap.numPlotsINLINE(), 0);
			s_iFloodStamp = 0;
		}

		if (++s_iFloodStamp == MAX_INT)
		{
			std::fill(s_aiFloodStamp.begin(), s_aiFloodStamp.end(), 0);
			s_iFloodStamp = 1;
		}

		s_apFloodQueue.clear();
		s_apFloodQueue.push_back(pStart);
		s_aiFloodStamp[kMap.plotNumINLINE(pStart->getX_INLINE(), pStart->getY_INLINE())] = s_iFloodStamp;

		for (size_t iNext = 0; iNext < s_apFloodQueue.size(); iNext++)
		{
			CvPlot* pPlot = s_apFloodQueue[iNext];

			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

				if (pAdjacentPlot == NULL)
				{
					continue;
				}

				int& iStamp = s_aiFloodStamp[kMap.plotNumINLINE(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE())];

				if (iStamp == s_iFloodStamp)
				{
					continue;
				}

				// plotGroupValid(pPlot, pAdjacentPlot); pPlot is in the group, so the first
				// test is that pAdjacentPlot is too
				if ((pAdjacentPlot->getPlotGroup(eOwner) == pGroup) && pAdjacentPlot->isTradeNetwork(eTeam) && pAdjacentPlot->isTradeNetworkConnected(pPlot, eTeam))
				{
					iStamp = s_iFloodStamp;
					s_apFloodQueue.push_back(pAdjacentPlot);
				}
			}
		}

		return (int)s_apFloodQueue.size();
	}
}

//
// A group known to be connected. recalculatePlots() floods a group from its first plot to
// learn whether every plot of it can still be reached; almost every time it can. A group that
// a flood found connected is now remembered as such, together with the plots whose trade
// connections may have changed since (connectionsChanged(): owner, route, terrain, feature,
// improvement, city, river, revealed, blockade; and every plot removed from the group).
// The connections of all other plots are as they were when the group was flooded, and the
// first plot is the same. A path of the last flood is broken only where it crosses changed
// plots, and a run of changed plots next to one another lies in one cluster of them. So every
// plot is still reached if, for each cluster, all the plots of the group next to its plots, and
// its plots still in the group, reach one another; a search from one of them, forward and
// backward along the flood's steps, checks that, and gives up after PLOT_GROUP_CHECK_LIMIT
// plots, when the group is flooded as before. What changes the
// connections of many plots at once makes groups not known: for war or peace, terrain or river
// trade, a vassal or open borders, the groups of the teams concerned, the only ones whose
// connections read them (connectionsChangedForTeam()); for a player changing team, every group
// (connectionsChangedEverywhere()). The flood's answer is the same either way.
//
// A group being joined to another made the result not known as well, since a connection may
// lead one way only: isTradeNetworkConnected() asks whether both plots are revealed only if
// its own plot has no owner, so a step from an owned plot the team has not revealed to an
// unowned one need not lead back. That is the only such case: every other test of it reads
// the same with the plots exchanged. So in a group all of whose plots the team has revealed
// (m_bKnownTwoWay) every step between two plots in the trade network leads both ways, and if
// the flood reaches every plot from the first, every plot reaches every other. Two such
// groups, joined by a step that also leads both ways, are one such group, whichever plot
// comes first: the joined group stays known (CvMap::combinePlotGroups(), isMergeKnown()).
// A group of one plot is connected, and is known from the start (init()); a plot that joins
// a group does so by a step the flood would take, as before.
//
// PLOT_GROUP_MERGE_FORGETS: a global define that makes a joined group not known, as before.
//
// PLOT_GROUP_FLOOD_ALWAYS: a global define that floods the group every time, as stock did.
// PLOT_GROUP_FLOOD_VERIFY: a global define for profile builds; set, a group found connected
// without a flood is flooded as well and the times the flood would have found it split are
// counted.
//
#define PLOT_GROUP_CHECK_LIMIT		(1024)
#define PLOT_GROUP_CHANGED_LIMIT	(64)

int CvPlotGroup::s_iConnectionEpoch = 0;
int CvPlotGroup::s_aiTeamConnectionEpoch[MAX_TEAMS];	// all 0

namespace
{
	bool plotGroupFloodAlways()
	{
		static int iAlways = -1;
		if (iAlways == -1)
		{
			iAlways = ((GC.getDefineINT("PLOT_GROUP_FLOOD_ALWAYS") != 0) ? 1 : 0);
		}
		return (iAlways != 0);
	}

	std::vector<int> s_aiCheckTarget;		// stamp: a plot the searches have to reach
	std::vector<int> s_aiCheckVisited;		// stamp: a plot a search has reached
	std::vector<CvPlot*> s_apCheckQueue;
	int s_iCheckStamp = 0;

	int nextCheckStamp()
	{
		const int iNumPlots = GC.getMapINLINE().numPlotsINLINE();

		if (((int)s_aiCheckTarget.size() != iNumPlots) || (s_iCheckStamp >= MAX_INT - 4))
		{
			s_aiCheckTarget.assign(iNumPlots, 0);
			s_aiCheckVisited.assign(iNumPlots, 0);
			s_iCheckStamp = 0;
		}
		return ++s_iCheckStamp;
	}

	int plotIndex(const CvPlot* pPlot)
	{
		return GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());
	}

	// From pStart along the steps of the flood (bForward) or against them, within pGroup, until
	// every target is reached. A step from a plot A of the group to a plot B is one the flood
	// takes: B is in the group, is in the trade network and is connected to A.
	bool reachesTargets(const CvPlotGroup* pGroup, CvPlot* pStart, int iTargets, int iTargetStamp, bool bForward)
	{
		CvMap& kMap = GC.getMapINLINE();
		const PlayerTypes eOwner = pGroup->getOwnerINLINE();
		const TeamTypes eTeam = GET_PLAYER(eOwner).getTeam();
		const int iVisitStamp = nextCheckStamp();
		int iFound = 1;

		s_apCheckQueue.clear();
		s_apCheckQueue.push_back(pStart);
		s_aiCheckVisited[plotIndex(pStart)] = iVisitStamp;

		for (size_t iNext = 0; (iNext < s_apCheckQueue.size()) && (iFound < iTargets); iNext++)
		{
			CvPlot* pPlot = s_apCheckQueue[iNext];

			// backward, the steps are into pPlot, which takes pPlot to be in the trade network
			if (!bForward && !(pPlot->isTradeNetwork(eTeam)))
			{
				continue;
			}

			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

				if ((pAdjacentPlot == NULL) || (pAdjacentPlot->getPlotGroup(eOwner) != pGroup))
				{
					continue;
				}

				const int iAdjacent = kMap.plotNumINLINE(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE());

				if (s_aiCheckVisited[iAdjacent] == iVisitStamp)
				{
					continue;
				}

				const bool bStep = (bForward ? (pAdjacentPlot->isTradeNetwork(eTeam) && pAdjacentPlot->isTradeNetworkConnected(pPlot, eTeam)) :
					pPlot->isTradeNetworkConnected(pAdjacentPlot, eTeam));

				if (bStep)
				{
					s_aiCheckVisited[iAdjacent] = iVisitStamp;
					s_apCheckQueue.push_back(pAdjacentPlot);

					if (s_aiCheckTarget[iAdjacent] == iTargetStamp)
					{
						iFound++;
					}

					if ((int)s_apCheckQueue.size() > PLOT_GROUP_CHECK_LIMIT)
					{
						return false;
					}
				}
			}
		}

		return (iFound >= iTargets);
	}
}

namespace
{
	// How many of the plots the last flood reached (countConnectedPlots()) are joined to pStart
	// by a rebuild: of two plots next to each other, the one later in the group's list joins
	// the other's group at its visit if it is connected to it. See rebuildMissedPlots().
	int countJoinedPlots(CvPlot* pStart, TeamTypes eTeam)
	{
		CvMap& kMap = GC.getMapINLINE();
		const int iVisitStamp = nextCheckStamp();

		s_apCheckQueue.clear();
		s_apCheckQueue.push_back(pStart);
		s_aiCheckVisited[plotIndex(pStart)] = iVisitStamp;

		for (size_t iNext = 0; iNext < s_apCheckQueue.size(); iNext++)
		{
			CvPlot* pPlot = s_apCheckQueue[iNext];
			const int iPlot = kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());

			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

				if (pAdjacentPlot == NULL)
				{
					continue;
				}

				const int iAdjacent = kMap.plotNumINLINE(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE());

				if ((s_aiFloodStamp[iAdjacent] != s_iFloodStamp) || (s_aiCheckVisited[iAdjacent] == iVisitStamp))
				{
					continue;
				}

				if ((s_aiListPlace[iAdjacent] > s_aiListPlace[iPlot]) ? pAdjacentPlot->isTradeNetworkConnected(pPlot, eTeam) : pPlot->isTradeNetworkConnected(pAdjacentPlot, eTeam))
				{
					s_aiCheckVisited[iAdjacent] = iVisitStamp;
					s_apCheckQueue.push_back(pAdjacentPlot);
				}
			}
		}

		return (int)s_apCheckQueue.size();
	}

#ifdef BRIDGED_PROFILE
	int verifyFind(std::vector<int>& aiParent, int iNode)
	{
		while (aiParent[iNode] != iNode)
		{
			aiParent[iNode] = aiParent[aiParent[iNode]];
			iNode = aiParent[iNode];
		}
		return iNode;
	}
#endif
}

// the plot is noted in the groups it is in
void CvPlotGroup::noteChangedInGroups(const CvPlot* pPlot)
{
	const int iPlot = plotIndex(pPlot);

	for (int iI = nextPlayerSlotInUse(-1, MAX_PLAYERS); iI < MAX_PLAYERS; iI = nextPlayerSlotInUse(iI, MAX_PLAYERS))
	{
		CvPlotGroup* pPlotGroup = pPlot->getPlotGroup((PlayerTypes)iI);

		if (pPlotGroup != NULL)
		{
			pPlotGroup->noteChangedPlot(iPlot);
		}
	}
}

void CvPlotGroup::connectionsChanged(const CvPlot* pPlot, TeamTypes eJoinTeam, bool bJoin)
{
	noteChangedInGroups(pPlot);

	// whether the plot joins a group, and whether a plot next to it joins the plot's, may change
	if (bJoin)
	{
		notePlotJoinAround(pPlot, 1, eJoinTeam);
	}
}

void CvPlotGroup::connectionsChangedAround(const CvPlot* pPlot)
{
	noteChangedInGroups(pPlot);

	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		const CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

		if (pAdjacentPlot != NULL)
		{
			noteChangedInGroups(pAdjacentPlot);
		}
	}

	notePlotJoinAround(pPlot, 2);
}

void CvPlotGroup::notePlotJoinAround(const CvPlot* pPlot, int iRange, TeamTypes eTeam)
{
	int aiPlots[25];
	int iNumPlots = 0;

	FAssert(iRange <= 2);

	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			const CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				aiPlots[iNumPlots++] = plotIndex(pLoopPlot);
			}
		}
	}

	for (int iI = nextPlayerSlotInUse(-1, MAX_PLAYERS); iI < MAX_PLAYERS; iI = nextPlayerSlotInUse(iI, MAX_PLAYERS))
	{
		if ((eTeam == NO_TEAM) || (GET_PLAYER((PlayerTypes)iI).getTeam() == eTeam))
		{
			GET_PLAYER((PlayerTypes)iI).notePlotGroupJoin(aiPlots, iNumPlots);
		}
	}
}

void CvPlotGroup::connectionsChangedEverywhere()
{
	s_iConnectionEpoch++;
}

void CvPlotGroup::connectionsChangedForTeam(TeamTypes eTeam)
{
	if ((eTeam >= 0) && (eTeam < MAX_TEAMS))
	{
		s_aiTeamConnectionEpoch[eTeam]++;
	}
}

bool CvPlotGroup::isKnown() const
{
	return ((m_iKnownEpoch == s_iConnectionEpoch) && (m_iKnownTeamEpoch == s_aiTeamConnectionEpoch[GET_PLAYER(getOwnerINLINE()).getTeam()]));
}

void CvPlotGroup::forgetConnected()
{
	m_iKnownEpoch = -1;
	m_iKnownTeamEpoch = -1;
	m_iKnownHead = -1;
	m_aiChangedPlots.clear();
	m_bKnownTwoWay = false;
}

namespace
{
	bool plotGroupMergeForgets()
	{
		static int iForgets = -1;
		if (iForgets == -1)
		{
			iForgets = (((GC.getDefineINT("PLOT_GROUP_MERGE_FORGETS") != 0) || plotGroupFloodAlways()) ? 1 : 0);
		}
		return (iForgets != 0);
	}
}

// Whether the flood would reach every plot of the group from its first plot now, every plot
// is revealed to the owner's team, and the first plot is in the trade network (the flood
// does not ask that of the plot it starts from): then every plot reaches every other.
bool CvPlotGroup::isMergeKnown()
{
	if (plotGroupMergeForgets() || !m_bKnownTwoWay)
	{
		return false;
	}

	CLLNode<XYCoords>* pHeadNode = headPlotsNode();

	if (pHeadNode == NULL)
	{
		return false;
	}

	const CvPlot* pHead = GC.getMapINLINE().plotSorenINLINE(pHeadNode->m_data.iX, pHeadNode->m_data.iY);

	return (isKnownConnected(pHead, true) && pHead->isTradeNetwork(GET_PLAYER(getOwnerINLINE()).getTeam()));
}

// The group has just had another joined to it, and the two were known as isMergeKnown() says.
void CvPlotGroup::setMergeKnown()
{
	CLLNode<XYCoords>* pHeadNode = headPlotsNode();

	m_iKnownEpoch = s_iConnectionEpoch;
	m_iKnownTeamEpoch = s_aiTeamConnectionEpoch[GET_PLAYER(getOwnerINLINE()).getTeam()];
	m_iKnownHead = plotIndex(GC.getMapINLINE().plotSorenINLINE(pHeadNode->m_data.iX, pHeadNode->m_data.iY));
	m_aiChangedPlots.clear();
	m_bKnownTwoWay = true;
}

void CvPlotGroup::plotUnrevealed(const CvPlot* pPlot, TeamTypes eTeam)
{
	for (int iI = nextPlayerSlotInUse(-1, MAX_PLAYERS); iI < MAX_PLAYERS; iI = nextPlayerSlotInUse(iI, MAX_PLAYERS))
	{
		if (GET_PLAYER((PlayerTypes)iI).getTeam() == eTeam)
		{
			CvPlotGroup* pPlotGroup = pPlot->getPlotGroup((PlayerTypes)iI);

			if (pPlotGroup != NULL)
			{
				pPlotGroup->m_bKnownTwoWay = false;
			}
		}
	}
}

void CvPlotGroup::noteChangedPlot(int iPlotIndex)
{
	if (!isKnown())
	{
		return;
	}

	if (std::find(m_aiChangedPlots.begin(), m_aiChangedPlots.end(), iPlotIndex) != m_aiChangedPlots.end())
	{
		return;
	}

	if ((int)m_aiChangedPlots.size() >= PLOT_GROUP_CHANGED_LIMIT)
	{
#ifdef BRIDGED_PROFILE
		static BridgedProfileSample kTooMany = { "plot group check: too many changed plots, forgotten" };
		bridgedProfileAdd(&kTooMany, 0);
#endif
		forgetConnected();
		return;
	}

	m_aiChangedPlots.push_back(iPlotIndex);
}

// Whether every plot of the group is known to be reached from pHead, the group's first plot,
// by the flood: see above.
bool CvPlotGroup::isKnownConnected(const CvPlot* pHead, bool bForMerge)
{
#ifdef BRIDGED_PROFILE
	// bForMerge: asked when two groups are joined (isMergeKnown()); nothing is flooded then
	static BridgedProfileSample aaSamples[2][6] = { {
		{ "plot group check: not known, flooded" }, { "plot group check: first plot changed, flooded" }, { "plot group check: nothing changed" },
		{ "plot group check: changes checked nearby" }, { "plot group check: nearby check failed, flooded; calls = changed plots" },
		{ "plot group check: plots to reach nearby" } }, {
		{ "plot group joined, check: not known" }, { "plot group joined, check: first plot changed" }, { "plot group joined, check: nothing changed" },
		{ "plot group joined, check: changes checked nearby" }, { "plot group joined, check: nearby check failed; calls = changed plots" },
		{ "plot group joined, check: plots to reach nearby" } } };
#define PLOT_GROUP_CHECK_ROW(i, n) bridgedProfileAdd(&aaSamples[bForMerge ? 1 : 0][i], 0, n)
#else
#define PLOT_GROUP_CHECK_ROW(i, n)
#endif

	if (!isKnown() || plotGroupFloodAlways())
	{
		PLOT_GROUP_CHECK_ROW(0, 1);
#ifdef BRIDGED_PROFILE
		if (!bForMerge)
		{
		static BridgedProfileSample aWhy[4] = { { "plot group not known: never flooded or forgotten; calls = plots" }, { "plot group not known: a player changed team; calls = plots" },
			{ "plot group not known: its team's relations or trade changed; calls = plots" }, { "plot group not known: off switch; calls = plots" } };
		bridgedProfileAdd(&aWhy[plotGroupFloodAlways() ? 3 : ((m_iKnownEpoch == -1) ? 0 : ((m_iKnownEpoch != s_iConnectionEpoch) ? 1 : 2))], 0, getLengthPlots());
		}
#endif
		return false;
	}

	const int iHead = plotIndex(pHead);

	if ((iHead != m_iKnownHead) || (std::find(m_aiChangedPlots.begin(), m_aiChangedPlots.end(), iHead) != m_aiChangedPlots.end()))
	{
		PLOT_GROUP_CHECK_ROW(1, 1);
		return false;
	}

	if (m_aiChangedPlots.empty())
	{
		PLOT_GROUP_CHECK_ROW(2, 1);
		return true;
	}

	// the clusters: changed plots next to one another
	CvMap& kMap = GC.getMapINLINE();
	const PlayerTypes eOwner = getOwnerINLINE();
	const int iNumChanged = (int)m_aiChangedPlots.size();
	int aiCluster[PLOT_GROUP_CHANGED_LIMIT];

	for (int i = 0; i < iNumChanged; i++)
	{
		aiCluster[i] = i;
	}
	for (int i = 0; i < iNumChanged; i++)
	{
		const CvPlot* pA = kMap.plotByIndexINLINE(m_aiChangedPlots[i]);

		for (int j = i + 1; j < iNumChanged; j++)
		{
			const CvPlot* pB = kMap.plotByIndexINLINE(m_aiChangedPlots[j]);

			if ((aiCluster[i] != aiCluster[j]) && (stepDistance(pA->getX_INLINE(), pA->getY_INLINE(), pB->getX_INLINE(), pB->getY_INLINE()) <= 1))
			{
				const int iOld = aiCluster[j];
				const int iNew = aiCluster[i];

				for (int k = 0; k < iNumChanged; k++)
				{
					if (aiCluster[k] == iOld)
					{
						aiCluster[k] = iNew;
					}
				}
			}
		}
	}

	// for each cluster, the plots to reach: its plots still in the group, and the others of the
	// group next to its plots
	for (int iCluster = 0; iCluster < iNumChanged; iCluster++)
	{
		bool bCluster = false;
		for (int i = 0; (i < iNumChanged) && !bCluster; i++)
		{
			bCluster = (aiCluster[i] == iCluster);
		}
		if (!bCluster)
		{
			continue;
		}

		const int iTargetStamp = nextCheckStamp();
		CvPlot* pStart = NULL;
		int iTargets = 0;

		for (int i = 0; i < iNumChanged; i++)
		{
			if (aiCluster[i] != iCluster)
			{
				continue;
			}

			CvPlot* pChanged = kMap.plotByIndexINLINE(m_aiChangedPlots[i]);

			for (int iI = -1; iI < NUM_DIRECTION_TYPES; iI++)
			{
				CvPlot* pPlot = ((iI == -1) ? pChanged : plotDirection(pChanged->getX_INLINE(), pChanged->getY_INLINE(), ((DirectionTypes)iI)));

				if ((pPlot == NULL) || (pPlot->getPlotGroup(eOwner) != this))
				{
					continue;
				}

				const int iPlot = kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());

				if (s_aiCheckTarget[iPlot] != iTargetStamp)
				{
					s_aiCheckTarget[iPlot] = iTargetStamp;
					iTargets++;

					if (pStart == NULL)
					{
						pStart = pPlot;
					}
				}
			}
		}

		PLOT_GROUP_CHECK_ROW(5, iTargets);

		if ((pStart != NULL) && !(reachesTargets(this, pStart, iTargets, iTargetStamp, true) && reachesTargets(this, pStart, iTargets, iTargetStamp, false)))
		{
			PLOT_GROUP_CHECK_ROW(4, (unsigned int)m_aiChangedPlots.size());
			return false;
		}
	}

	PLOT_GROUP_CHECK_ROW(3, 1);
	m_aiChangedPlots.clear();
	return true;
#undef PLOT_GROUP_CHECK_ROW
}

// Public Functions...

CvPlotGroup::CvPlotGroup()
{
	m_paiNumBonuses = NULL;

	reset(0, NO_PLAYER, true);
}


CvPlotGroup::~CvPlotGroup()
{
	uninit();
}


void CvPlotGroup::init(int iID, PlayerTypes eOwner, CvPlot* pPlot)
{
	//--------------------------------
	// Init saved data
	reset(iID, eOwner);

	//--------------------------------
	// Init non-saved data

	//--------------------------------
	// Init other game data
	addPlot(pPlot);

	// a group of one plot is connected: see isKnownConnected()
	if (!plotGroupMergeForgets())
	{
		const TeamTypes eTeam = GET_PLAYER(eOwner).getTeam();

		m_iKnownEpoch = s_iConnectionEpoch;
		m_iKnownTeamEpoch = s_aiTeamConnectionEpoch[eTeam];
		m_iKnownHead = plotIndex(pPlot);
		m_aiChangedPlots.clear();
		m_bKnownTwoWay = pPlot->isRevealed(eTeam, false);
	}
}


void CvPlotGroup::uninit()
{
	SAFE_DELETE_ARRAY(m_paiNumBonuses);

	m_plots.clear();
}

// FUNCTION: reset()
// Initializes data members that are serialized.
void CvPlotGroup::reset(int iID, PlayerTypes eOwner, bool bConstructorCall)
{
	int iI;

	//--------------------------------
	// Uninit class
	uninit();

	m_iID = iID;
	m_eOwner = eOwner;

	forgetConnected();

	if (!bConstructorCall)
	{
		FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated in CvPlotGroup::reset");
		m_paiNumBonuses = new int [GC.getNumBonusInfos()];
		for (iI = 0; iI < GC.getNumBonusInfos(); iI++)
		{
			m_paiNumBonuses[iI] = 0;
		}
	}
}


void CvPlotGroup::addPlot(CvPlot* pPlot)
{
	XYCoords xy;

	xy.iX = pPlot->getX_INLINE();
	xy.iY = pPlot->getY_INLINE();

	insertAtEndPlots(xy);

	// see isMergeKnown()
	if (m_bKnownTwoWay && !(pPlot->isRevealed(GET_PLAYER(getOwnerINLINE()).getTeam(), false)))
	{
		m_bKnownTwoWay = false;
	}

	pPlot->setPlotGroup(getOwnerINLINE(), this);
}


void CvPlotGroup::removePlot(CvPlot* pPlot)
{
	CLLNode<XYCoords>* pPlotNode;

	// the group without this plot is checked by the next recalculatePlots()
	noteChangedPlot(plotIndex(pPlot));

	pPlotNode = headPlotsNode();

	while (pPlotNode != NULL)
	{
		if (GC.getMapINLINE().plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY) == pPlot)
		{
			pPlot->setPlotGroup(getOwnerINLINE(), NULL);

			pPlotNode = deletePlotsNode(pPlotNode); // can delete this PlotGroup...
			break;
		}
		else
		{
			pPlotNode = nextPlotsNode(pPlotNode);
		}
	}
}


void CvPlotGroup::recalculatePlots()
{
	PROFILE_FUNC();

	CLLNode<XYCoords>* pPlotNode;
	CvPlot* pPlot = NULL;
	PlayerTypes eOwner;
	int iCount = 0;

	eOwner = getOwnerINLINE();

	PROBE_LAP_START(kLap)	// the rows "plot group check time: ..."
	pPlotNode = headPlotsNode();

	if (pPlotNode != NULL)
	{
		pPlot = GC.getMapINLINE().plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

		const bool bKnownConnected = isKnownConnected(pPlot);
		PROBE_LAP(kLap, "plot group check time: what is known, and the check near changes")
		if (bKnownConnected)
		{
#ifdef BRIDGED_PROFILE
			static int iFloodVerify = -1;
			if (iFloodVerify == -1)
			{
				iFloodVerify = ((GC.getDefineINT("PLOT_GROUP_FLOOD_VERIFY") != 0) ? 1 : 0);
			}
			if (iFloodVerify != 0)
			{
				static BridgedProfileSample aKnownVerify[2] = { { "plot group check verify: flood agrees" }, { "plot group check verify: FLOOD FINDS IT SPLIT" } };
				bridgedProfileAdd(&aKnownVerify[(countConnectedPlots(pPlot, eOwner) == getLengthPlots()) ? 0 : 1], 0);
			}
#endif
			return;
		}

		iCount = countConnectedPlots(pPlot, eOwner);	// see above
		PROBE_LAP(kLap, "plot group check time: floods")

#ifdef BRIDGED_PROFILE
		static BridgedProfileSample aSamples[3] = {
			{ "plot group: still connected" }, { "plot group: split, built again" }, { "plot group verify: FLOOD COUNT DIFFERS" } };
		static int iVerify = -1;
		if (iVerify == -1)
		{
			iVerify = (GC.getDefineINT("PLOT_GROUP_VERIFY") != 0) ? 1 : 0;
		}
		if (iVerify != 0)
		{
			int iExeCount = 0;
			gDLL->getFAStarIFace()->SetData(&GC.getPlotGroupFinder(), &iExeCount);
			gDLL->getFAStarIFace()->GeneratePath(&GC.getPlotGroupFinder(), pPlot->getX_INLINE(), pPlot->getY_INLINE(), -1, -1, false, eOwner);
			if (iExeCount != iCount)
			{
				bridgedProfileAdd(&aSamples[2], 0);
			}
		}
		bridgedProfileAdd(&aSamples[(iCount == getLengthPlots()) ? 0 : 1], 0);
#endif

		if (iCount == getLengthPlots())
		{
			m_iKnownEpoch = s_iConnectionEpoch;
			m_iKnownTeamEpoch = s_aiTeamConnectionEpoch[GET_PLAYER(eOwner).getTeam()];
			m_iKnownHead = plotIndex(pPlot);
			m_aiChangedPlots.clear();

			// the flood's queue holds every plot of the group: see isMergeKnown()
			m_bKnownTwoWay = true;
			const TeamTypes eKnownTeam = GET_PLAYER(eOwner).getTeam();
			for (size_t iPlot = 0; iPlot < s_apFloodQueue.size(); iPlot++)
			{
				if (!(s_apFloodQueue[iPlot]->isRevealed(eKnownTeam, false)))
				{
					m_bKnownTwoWay = false;
					break;
				}
			}
			return;
		}
	}

#ifdef BRIDGED_PROFILE
	// what the split is put down to, how large the group was and how much of it the flood
	// still reached: the rows "pg split ..."
	const unsigned long long uiSplitStart = bridgedProfileTicks();
	const int iSplitPlots = getLengthPlots();
	char szSplitCause[48];
	_snprintf(szSplitCause, sizeof(szSplitCause), "%s%s", ((g_szPlotGroupCause != NULL) ? g_szPlotGroupCause : "?"), ((g_iBridgedPythonDepth > 0) ? ", py" : ""));
	szSplitCause[sizeof(szSplitCause) - 1] = '\0';
#endif

	// the group may be gone after either
	if ((pPlotNode == NULL) || !rebuildMissedPlots(pPlot, iCount))
	{
		rebuildPlots();
	}

#ifdef BRIDGED_PROFILE
	{
		const unsigned long long uiSplitTicks = bridgedProfileTicks() - uiSplitStart;
		static BridgedProfileSample aSize[5] = { { "pg split size: under 16 plots" }, { "pg split size: 16 to 127 plots" }, { "pg split size: 128 to 1023 plots" },
			{ "pg split size: 1024 to 2047 plots" }, { "pg split size: 2048 plots and more" } };
		static BridgedProfileSample aLost[4] = { { "pg split, flood missed: 1 to 3 plots" }, { "pg split, flood missed: 4 to 31 plots" },
			{ "pg split, flood missed: 32 plots up to half" }, { "pg split, flood missed: over half" } };
		const int iMissed = iSplitPlots - iCount;

		bridgedProfileAdd(bridgedProfilePythonSample("pg split by ", "", szSplitCause), uiSplitTicks);
		bridgedProfileAdd(bridgedProfilePythonSample("pg split plots by ", "", szSplitCause), 0, iSplitPlots);
		bridgedProfileAdd(bridgedProfilePythonSample("pg split missed plots by ", "", szSplitCause), 0, iMissed);
		bridgedProfileAdd(&aSize[(iSplitPlots < 16) ? 0 : ((iSplitPlots < 128) ? 1 : ((iSplitPlots < 1024) ? 2 : ((iSplitPlots < 2048) ? 3 : 4)))], uiSplitTicks);
		bridgedProfileAdd(&aLost[(iMissed <= 3) ? 0 : ((iMissed < 32) ? 1 : ((iMissed * 2 <= iSplitPlots) ? 2 : 3))], uiSplitTicks);
	}
#endif
}


// Every plot is taken out of the group and has each join a group again, in the order of the
// group's list: what stock does with a group that the flood found split.
void CvPlotGroup::rebuildPlots()
{
	CLLNode<XYCoords>* pPlotNode;
	CvPlot* pPlot;
	CLinkList<XYCoords> oldPlotGroup;
	XYCoords xy;
	const PlayerTypes eOwner = getOwnerINLINE();

	PROBE_LAP_START(kLap)	// the rows "plot group check time: ..."
	oldPlotGroup.clear();

	pPlotNode = headPlotsNode();

	while (pPlotNode != NULL)
	{
		pPlot = GC.getMapINLINE().plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

		FAssertMsg(pPlot != NULL, "Plot is not assigned a valid value");

		xy.iX = pPlot->getX_INLINE();
		xy.iY = pPlot->getY_INLINE();

		oldPlotGroup.insertAtEnd(xy);

		pPlot->setPlotGroup(eOwner, NULL);

		pPlotNode = deletePlotsNode(pPlotNode); // will delete this PlotGroup...
	}
	PROBE_LAP(kLap, "plot group check time: a split group's plots taken out")

	pPlotNode = oldPlotGroup.head();

	while (pPlotNode != NULL)
	{
		pPlot = GC.getMapINLINE().plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

		FAssertMsg(pPlot != NULL, "Plot is not assigned a valid value");

		pPlot->updatePlotGroup(eOwner, true);

		pPlotNode = oldPlotGroup.deleteNode(pPlotNode);
	}
	PROBE_LAP(kLap, "plot group check time: a split group's plots joined again")
}


//
// A split group built again from the plots the flood missed. Stock rebuilds the whole group
// (rebuildPlots()) whenever the flood from its first plot does not reach every plot. Nearly
// always the flood has missed a few plots of hundreds or thousands: plots that left the
// trade network without leaving the group (the land around a city that changed hands, the
// land of a team now at war), or a few plots cut off by one that left.
//
// The rebuild visits the plots in the order of the group's list, and a plot joins the
// groups of the plots next to it that have one by then and that it is connected to. A
// step between two plots leads both ways unless one of them has no owner and the other
// has one and is not revealed to the owner's team: then only the owned plot is connected
// to the other (see isKnownConnected()), and the two are joined only if the owned plot is
// visited after the other. Apart from such pairs, no plot the flood missed is connected
// to one it reached, and the plots it reached, which are connected to one another, are
// one group after the rebuild as well. So only the plots the flood missed are taken out,
// and then join a group again, in the order of the group's list; the group keeps the
// others. With such pairs:
// - both plots reached by the flood, the owned one first in the list: the rebuild does not
//   join them there. Whether it still leaves the plots the flood reached in one group is
//   found by a flood along the joins it does make (countJoinedPlots()).
// - the owned plot reached and the other missed, the other first in the list: the rebuild
//   joins the group of the plot missed to the plots reached. The owned plot is visited once
//   more when the plots missed have their groups.
//
// The rebuild does three more things to the part that is kept.
// - Each of the owner's cities in it loses every resource of the group and gets it back. In
//   the end nothing has changed, but a city that a resource does something for has had its
//   citizens marked for another look and its kept ranks dropped (CvCity::processBonus()).
//   CvCity::cyclePlotGroupBonuses() does the same to them.
// - Each plot is visited, and one that can by now join another group of the player does
//   (a change made without the plot groups being updated, or a plot next to it that got a
//   group it is connected to one way only). Those plots are noted for the player
//   (CvPlayer::isPlotGroupJoinNoted()) and are visited here, unless this is
//   CvPlayer::updatePlotGroups() checking its groups, which visits them next.
// - The group's resources are counted from nothing. They are counted again here
//   (CvPlot::addPlotGroupBonuses()).
//
// What is left different from the rebuild is that the kept part keeps its ID and the order
// of its list, where the rebuild makes a new group whose list is in the order the plots
// joined it. Nothing reads the ID. The order of the list, and with it the plot that is
// first, is read here only: by the flood, which starts from the first plot, and by the
// next rebuild, which visits the plots in that order. With connections that lead both ways
// neither depends on it. With a pair of plots as above the next flood can find a group
// split from one first plot and whole from another, and the next rebuild can join the pair
// in one order and leave it apart in the other, until the player's plot groups are next
// updated. So this is tier 2 (see BridgedTiers.h): the same game every time, but not
// certainly the stock one, and a REPRODUCE_BTS build rebuilds the whole group. The two
// seeded games are the stock games on every turn with it.
//
// If the group's first plot has left the trade network (the flood does not ask that of the
// plot it starts from), the part kept is what a flood reaches from the first plot of the
// list that is in it. The whole group is rebuilt as before if no plot is, if the rebuild
// would leave the plots the flood reached in more than one group, or if a plot would have
// to join one plot missed and not another.
//
// PLOT_GROUP_REBUILD_WHOLE: a global define that rebuilds the whole group, as stock did.
// PLOT_GROUP_REBUILD_VERIFY: a global define for profile builds; set, the kept part is then
// rebuilt as well, and the times that leaves it other plots, resources, resources in a city
// or cities marked are counted; and the groups at the end are compared with those that the
// visits of a rebuild give, worked out apart.
//
// pHead is the group's first plot, and countConnectedPlots() has just flooded from it and
// reached iReached plots.
// Returns false if nothing was done.
//
PlayerTypes CvPlotGroup::s_eJoinPassPlayer = NO_PLAYER;

static bool plotGroupRebuildMissed()
{
#ifdef REPRODUCE_BTS
	return false;
#else
	static int iWhole = -1;

	if (iWhole == -1)
	{
		iWhole = ((GC.getDefineINT("PLOT_GROUP_REBUILD_WHOLE") != 0) ? 1 : 0);
	}

	return (iWhole == 0);
#endif
}

bool CvPlotGroup::rebuildMissedPlots(CvPlot* pHead, int iReached)
{
#ifdef BRIDGED_PROFILE
	static BridgedProfileSample aPaths[5] = { { "pg rebuild: only the plots the flood missed" }, { "pg rebuild: whole, off switch" },
		{ "pg rebuild: whole, no plot in the network" }, { "pg rebuild: whole, a plot joins one plot missed and not another" },
		{ "pg rebuild: whole, the rebuild leaves the plots reached apart" } };
	static BridgedProfileSample kOtherStart = { "pg rebuild: flooded again, first plot not in the network" };
	static BridgedProfileSample kJoins = { "pg rebuild: plots of the kept part visited; calls = plots" };
	const unsigned long long uiPathStart = bridgedProfileTicks();
#define PLOT_GROUP_REBUILD_ROW(i) bridgedProfileAdd(&aPaths[i], bridgedProfileTicks() - uiPathStart)
#else
#define PLOT_GROUP_REBUILD_ROW(i)
#endif

	if (!plotGroupRebuildMissed())
	{
		PLOT_GROUP_REBUILD_ROW(1);
		return false;
	}

	CvMap& kMap = GC.getMapINLINE();
	const PlayerTypes eOwner = getOwnerINLINE();
	const TeamTypes eTeam = GET_PLAYER(eOwner).getTeam();
	CLLNode<XYCoords>* pPlotNode;
	PROBE_LAP_START(kLap)	// the rows "pg rebuild time: ..."

	// the first plot of the list that is in the trade network; where each plot is in the
	// list; the plots that may have a connection that leads one way only
	if ((int)s_aiListPlace.size() != kMap.numPlotsINLINE())
	{
		s_aiListPlace.assign(kMap.numPlotsINLINE(), 0);
	}

	std::vector<CvPlot*> apOneWay;
	CvPlot* pStart = NULL;
	int iPlace = 0;

	for (pPlotNode = headPlotsNode(); pPlotNode != NULL; pPlotNode = nextPlotsNode(pPlotNode))
	{
		CvPlot* pPlot = kMap.plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

		s_aiListPlace[kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE())] = iPlace++;

		if (pPlot->isOwned() && !(pPlot->isRevealed(eTeam, false)))
		{
			apOneWay.push_back(pPlot);
		}

		if ((pStart == NULL) && pPlot->isTradeNetwork(eTeam))
		{
			pStart = pPlot;
		}
	}

	if (pStart == NULL)
	{
		PLOT_GROUP_REBUILD_ROW(2);
		return false;
	}

	if (pStart != pHead)
	{
		iReached = countConnectedPlots(pStart, eOwner);
#ifdef BRIDGED_PROFILE
		bridgedProfileAdd(&kOtherStart, 0);
#endif
	}

	// The connections that lead one way only: see above. The plot with an owner, if the flood
	// reached it, is joined to the other by the rebuild if the other is in the trade network
	// and before it in the list.
	// - The flood reached the other too: if the rebuild does not join the two, whether the
	//   plots the flood reached still end in one group is looked at below.
	// - The flood missed the other: if the rebuild joins the two, the plot is visited again
	//   once the plots missed have their groups; it must not then join one the rebuild does not.
	std::vector<CvPlot*> apRevisit;
	bool bNotJoined = false;

	for (size_t iOneWay = 0; iOneWay < apOneWay.size(); iOneWay++)
	{
		CvPlot* pPlot = apOneWay[iOneWay];
		const int iPlot = kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());

		if (s_aiFloodStamp[iPlot] != s_iFloodStamp)
		{
			continue;
		}

		bool bJoinsMissed = false;
		bool bLeavesMissed = false;

		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			const CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

			if ((pAdjacentPlot != NULL) && !(pAdjacentPlot->isOwned()) && (pAdjacentPlot->getPlotGroup(eOwner) == this) && pPlot->isTradeNetworkConnected(pAdjacentPlot, eTeam))
			{
				const int iAdjacent = kMap.plotNumINLINE(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE());
				const bool bBefore = (s_aiListPlace[iAdjacent] < s_aiListPlace[iPlot]);

				if (s_aiFloodStamp[iAdjacent] == s_iFloodStamp)
				{
					if (!bBefore)
					{
						bNotJoined = true;
					}
				}
				else if (pAdjacentPlot->isTradeNetwork(eTeam))
				{
					(bBefore ? bJoinsMissed : bLeavesMissed) = true;
				}
			}
		}

		if (bJoinsMissed)
		{
			if (bLeavesMissed)
			{
				PLOT_GROUP_REBUILD_ROW(3);
				return false;
			}
			apRevisit.push_back(pPlot);
		}
	}

	if (bNotJoined && (countJoinedPlots(pStart, eTeam) != iReached))
	{
		PLOT_GROUP_REBUILD_ROW(4);
		return false;
	}

#ifdef BRIDGED_PROFILE
	static int iVerify = -1;
	if (iVerify == -1)
	{
		iVerify = ((GC.getDefineINT("PLOT_GROUP_REBUILD_VERIFY") != 0) ? 1 : 0);
	}

	// verify: the groups that the visits of a whole rebuild give, worked out apart from the
	// code here. Each plot of the group, in the order of the list, joins the groups of the
	// plots next to it that have one by then and that it is connected to.
	std::vector<CvPlot*> apVerifyPlots;		// the group's plots, then plots of other groups next to them
	std::vector<int> aiVerifyParent;
	std::vector<char> abVerifyGrouped;
	if (iVerify != 0)
	{
		std::vector<char> abOther(kMap.numPlotsINLINE(), 0);
		std::map<const CvPlotGroup*, int> aOtherGroups;

		aiVerifyParent.resize(kMap.numPlotsINLINE());
		abVerifyGrouped.assign(kMap.numPlotsINLINE(), 0);
		for (int iI = 0; iI < kMap.numPlotsINLINE(); iI++)
		{
			aiVerifyParent[iI] = iI;
		}
		for (pPlotNode = headPlotsNode(); pPlotNode != NULL; pPlotNode = nextPlotsNode(pPlotNode))
		{
			apVerifyPlots.push_back(kMap.plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY));
		}

		const size_t iNumGroupPlots = apVerifyPlots.size();

		for (size_t iVerifyPlot = 0; iVerifyPlot < iNumGroupPlots; iVerifyPlot++)
		{
			CvPlot* pPlot = apVerifyPlots[iVerifyPlot];
			const int iPlot = kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());

			if (!(pPlot->isTradeNetwork(eTeam)))
			{
				continue;
			}

			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

				if (pAdjacentPlot == NULL)
				{
					continue;
				}

				const int iAdjacent = kMap.plotNumINLINE(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE());
				const CvPlotGroup* pAdjacentPlotGroup = pAdjacentPlot->getPlotGroup(eOwner);
				bool bGrouped = false;

				if (pAdjacentPlotGroup == this)
				{
					bGrouped = (abVerifyGrouped[iAdjacent] != 0);
				}
				else if (pAdjacentPlotGroup != NULL)
				{
					bGrouped = true;

					if (abOther[iAdjacent] == 0)
					{
						abOther[iAdjacent] = 1;
						apVerifyPlots.push_back(pAdjacentPlot);

						std::map<const CvPlotGroup*, int>::iterator it = aOtherGroups.find(pAdjacentPlotGroup);
						if (it == aOtherGroups.end())
						{
							aOtherGroups[pAdjacentPlotGroup] = iAdjacent;
						}
						else
						{
							aiVerifyParent[verifyFind(aiVerifyParent, iAdjacent)] = verifyFind(aiVerifyParent, it->second);
						}
					}
				}

				if (bGrouped && pPlot->isTradeNetworkConnected(pAdjacentPlot, eTeam))
				{
					aiVerifyParent[verifyFind(aiVerifyParent, iPlot)] = verifyFind(aiVerifyParent, iAdjacent);
				}
			}

			abVerifyGrouped[iPlot] = 1;
		}

		for (size_t iVerifyPlot = iNumGroupPlots; iVerifyPlot < apVerifyPlots.size(); iVerifyPlot++)
		{
			abVerifyGrouped[plotIndex(apVerifyPlots[iVerifyPlot])] = 1;
		}
	}
#endif

	PROBE_LAP(kLap, "pg rebuild time: what the rebuild would do worked out")

	// the plots the flood missed are taken out, as rebuildPlots() does; pStart stays, so
	// the group does
	std::vector<CvPlot*> apMissed;
	bool bAllRevealed = true;
	pPlotNode = headPlotsNode();

	while (pPlotNode != NULL)
	{
		CvPlot* pPlot = kMap.plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

		if (s_aiFloodStamp[kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE())] != s_iFloodStamp)
		{
			apMissed.push_back(pPlot);
			pPlot->setPlotGroup(eOwner, NULL);
			pPlotNode = deletePlotsNode(pPlotNode);
		}
		else
		{
			if (bAllRevealed && !(pPlot->isRevealed(eTeam, false)))
			{
				bAllRevealed = false;
			}
			pPlotNode = nextPlotsNode(pPlotNode);
		}
	}

	PROBE_LAP(kLap, "pg rebuild time: the plots missed taken out")

	// The group's resources are counted again from the plots kept, as the rebuild does: a
	// change that the group was not told of is made up for here as it is there.
	{
		const int iNumBonuses = GC.getNumBonusInfos();
		std::vector<int> aiBonuses(iNumBonuses, 0);

		for (pPlotNode = headPlotsNode(); pPlotNode != NULL; pPlotNode = nextPlotsNode(pPlotNode))
		{
			const CvPlot* pPlot = kMap.plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

			if (pPlot->getOwnerINLINE() == eOwner)
			{
				pPlot->addPlotGroupBonuses(&aiBonuses[0]);
			}
		}
		for (int iBonus = 0; iBonus < iNumBonuses; iBonus++)
		{
			if (aiBonuses[iBonus] != m_paiNumBonuses[iBonus])
			{
#ifdef BRIDGED_PROFILE
				static BridgedProfileSample kRecount = { "pg rebuild: a resource of the kept part counted differently" };
				bridgedProfileAdd(&kRecount, 0);
#endif
				changeNumBonuses(((BonusTypes)iBonus), (aiBonuses[iBonus] - m_paiNumBonuses[iBonus]));
			}
		}
	}

	PROBE_LAP(kLap, "pg rebuild time: resources counted again")

	// the owner's cities in the part kept
	CvPlayer& kOwner = GET_PLAYER(eOwner);
	std::vector<CvCity*> apCities;
	int iLoop;

	for (CvCity* pCity = kOwner.firstCity(&iLoop); pCity != NULL; pCity = kOwner.nextCity(&iLoop))
	{
		CvPlot* pCityPlot = pCity->plot();

		if ((pCityPlot->getPlotCity() == pCity) && (pCityPlot->getPlotGroup(eOwner) == this))
		{
			apCities.push_back(pCity);
		}
	}

#ifdef BRIDGED_PROFILE
	std::vector<char> abDirtyBefore;
	if (iVerify != 0)
	{
		for (size_t iCity = 0; iCity < apCities.size(); iCity++)
		{
			abDirtyBefore.push_back(apCities[iCity]->AI_isAssignWorkDirty() ? 1 : 0);
		}
	}
#endif

	for (size_t iCity = 0; iCity < apCities.size(); iCity++)
	{
		apCities[iCity]->cyclePlotGroupBonuses();
	}

	PROBE_LAP(kLap, "pg rebuild time: cities lose and get the resources")

	// what is left is what the flood reached, from its first plot
	m_iKnownEpoch = s_iConnectionEpoch;
	m_iKnownTeamEpoch = s_aiTeamConnectionEpoch[eTeam];
	m_iKnownHead = plotIndex(pStart);
	m_aiChangedPlots.clear();
	m_bKnownTwoWay = bAllRevealed;

	// the plots kept that a visit may do something on
	std::vector<CvPlot*> apVisit;

#ifdef BRIDGED_PROFILE
	if (iVerify != 0)
	{
		// The kept part is rebuilt as stock would, in place of the visits; before that, whether a
		// visit to a plot that is not noted would have joined it to another group.
		static BridgedProfileSample aVerify[7] = { { "pg rebuild verify: the whole rebuild leaves the same" }, { "pg rebuild verify: THE KEPT PART SPLIT" },
			{ "pg rebuild verify: OTHER RESOURCES IN THE GROUP" }, { "pg rebuild verify: OTHER RESOURCES IN A CITY" }, { "pg rebuild verify: OTHER CITIES MARKED" },
			{ "pg rebuild verify: A PLOT NOT NOTED JOINS A GROUP" }, { "pg rebuild verify: joined to another group, as noted" } };
		const int iNumBonuses = GC.getNumBonusInfos();
		std::vector<CvPlot*> apKept;
		std::vector<int> aiGroupBonuses;
		std::vector<int> aiCityBonuses;
		std::vector<char> abDirtyAfter;
		int iWrong = 0;

		for (pPlotNode = headPlotsNode(); pPlotNode != NULL; pPlotNode = nextPlotsNode(pPlotNode))
		{
			CvPlot* pPlot = kMap.plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

			apKept.push_back(pPlot);

			if (!(kOwner.isPlotGroupJoinNoted(kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE()))) && pPlot->isTradeNetwork(eTeam))
			{
				for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
				{
					CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

					if (pAdjacentPlot != NULL)
					{
						const CvPlotGroup* pAdjacentPlotGroup = pAdjacentPlot->getPlotGroup(eOwner);

						if ((pAdjacentPlotGroup != NULL) && (pAdjacentPlotGroup != this) && pPlot->isTradeNetworkConnected(pAdjacentPlot, eTeam))
						{
							iWrong = 5;
						}
					}
				}
			}
		}
		for (int iBonus = 0; iBonus < iNumBonuses; iBonus++)
		{
			aiGroupBonuses.push_back(getNumBonuses((BonusTypes)iBonus));
		}
		for (size_t iCity = 0; iCity < apCities.size(); iCity++)
		{
			abDirtyAfter.push_back(apCities[iCity]->AI_isAssignWorkDirty() ? 1 : 0);
			apCities[iCity]->AI_setAssignWorkDirty(abDirtyBefore[iCity] != 0);
			for (int iBonus = 0; iBonus < iNumBonuses; iBonus++)
			{
				aiCityBonuses.push_back(apCities[iCity]->getNumBonuses((BonusTypes)iBonus));
			}
		}

		rebuildPlots();	// this group is gone

		CvPlotGroup* pRebuilt = apKept[0]->getPlotGroup(eOwner);

		for (size_t iPlot = 0; (iPlot < apKept.size()) && (iWrong == 0); iPlot++)
		{
			if ((pRebuilt == NULL) || (apKept[iPlot]->getPlotGroup(eOwner) != pRebuilt))
			{
				iWrong = 1;
			}
		}
		if ((iWrong == 0) && (pRebuilt->getLengthPlots() != (int)apKept.size()))
		{
			iWrong = 6;	// more resources, and cities marked for them
		}
		for (int iBonus = 0; (iBonus < iNumBonuses) && (iWrong == 0); iBonus++)
		{
			if (pRebuilt->getNumBonuses((BonusTypes)iBonus) != aiGroupBonuses[iBonus])
			{
				iWrong = 2;
			}
		}
		for (size_t iCity = 0; (iCity < apCities.size()) && (iWrong == 0); iCity++)
		{
			for (int iBonus = 0; iBonus < iNumBonuses; iBonus++)
			{
				if (apCities[iCity]->getNumBonuses((BonusTypes)iBonus) != aiCityBonuses[iCity * iNumBonuses + iBonus])
				{
					iWrong = 3;
				}
			}
			if ((iWrong == 0) && ((apCities[iCity]->AI_isAssignWorkDirty() ? 1 : 0) != abDirtyAfter[iCity]))
			{
				iWrong = 4;
			}
		}
		bridgedProfileAdd(&aVerify[iWrong], 0);
	}
	else
#endif
	if (s_eJoinPassPlayer != eOwner)
	{
		for (pPlotNode = headPlotsNode(); pPlotNode != NULL; pPlotNode = nextPlotsNode(pPlotNode))
		{
			CvPlot* pPlot = kMap.plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);

			if (kOwner.isPlotGroupJoinNoted(kMap.plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE())))
			{
				apVisit.push_back(pPlot);
			}
		}
	}

	// a visit may join this group to another
	for (size_t iVisit = 0; iVisit < apVisit.size(); iVisit++)
	{
		apVisit[iVisit]->updatePlotGroup(eOwner, false);
	}
#ifdef BRIDGED_PROFILE
	bridgedProfileAdd(&kJoins, 0, (unsigned int)apVisit.size());
#endif

	PROBE_LAP(kLap, "pg rebuild time: plots noted visited")

	// the plots taken out join a group again, as in rebuildPlots()
	for (size_t iMissed = 0; iMissed < apMissed.size(); iMissed++)
	{
		apMissed[iMissed]->updatePlotGroup(eOwner, true);
	}

	// the plots that the rebuild joins to plots the flood missed: see above
	for (size_t iRevisit = 0; iRevisit < apRevisit.size(); iRevisit++)
	{
		apRevisit[iRevisit]->updatePlotGroup(eOwner, false);
	}

	PROBE_LAP(kLap, "pg rebuild time: the plots missed joined again")

#ifdef BRIDGED_PROFILE
	static BridgedProfileSample kRevisit = { "pg rebuild: plots joined to plots missed, one way; calls = plots" };
	static BridgedProfileSample kJoinFlood = { "pg rebuild: flooded along the joins of a rebuild" };
	bridgedProfileAdd(&kRevisit, 0, (unsigned int)apRevisit.size());
	if (bNotJoined)
	{
		bridgedProfileAdd(&kJoinFlood, 0);
	}

	if (iVerify != 0)
	{
		static BridgedProfileSample aGroups[2] = { { "pg rebuild verify: the groups the visits of a rebuild give" }, { "pg rebuild verify: OTHER GROUPS THAN THE VISITS GIVE" } };
		std::map<int, const CvPlotGroup*> aRootGroup;
		std::map<const CvPlotGroup*, int> aGroupRoot;
		bool bSame = true;

		for (size_t iVerifyPlot = 0; (iVerifyPlot < apVerifyPlots.size()) && bSame; iVerifyPlot++)
		{
			const int iPlot = plotIndex(apVerifyPlots[iVerifyPlot]);
			const CvPlotGroup* pGroup = apVerifyPlots[iVerifyPlot]->getPlotGroup(eOwner);

			if (abVerifyGrouped[iPlot] == 0)
			{
				bSame = (pGroup == NULL);
				continue;
			}
			if (pGroup == NULL)
			{
				bSame = false;
				continue;
			}

			const int iRoot = verifyFind(aiVerifyParent, iPlot);
			std::map<int, const CvPlotGroup*>::iterator itRoot = aRootGroup.find(iRoot);
			std::map<const CvPlotGroup*, int>::iterator itGroup = aGroupRoot.find(pGroup);

			if (itRoot == aRootGroup.end())
			{
				aRootGroup[iRoot] = pGroup;
			}
			else if (itRoot->second != pGroup)
			{
				bSame = false;
			}
			if (itGroup == aGroupRoot.end())
			{
				aGroupRoot[pGroup] = iRoot;
			}
			else if (itGroup->second != iRoot)
			{
				bSame = false;
			}
		}
		bridgedProfileAdd(&aGroups[bSame ? 0 : 1], 0);
	}
#endif

	PLOT_GROUP_REBUILD_ROW(0);
	return true;
#undef PLOT_GROUP_REBUILD_ROW
}


int CvPlotGroup::getID() const
{
	return m_iID;
}


void CvPlotGroup::setID(int iID)
{
	m_iID = iID;
}


PlayerTypes CvPlotGroup::getOwner() const
{
	return getOwnerINLINE();
}


int CvPlotGroup::getNumBonuses(BonusTypes eBonus) const
{
	FAssertMsg(eBonus >= 0, "eBonus is expected to be non-negative (invalid Index)");
	FAssertMsg(eBonus < GC.getNumBonusInfos(), "eBonus is expected to be within maximum bounds (invalid Index)");
	return m_paiNumBonuses[eBonus];
}


bool CvPlotGroup::hasBonus(BonusTypes eBonus)
{
	return(getNumBonuses(eBonus) > 0);
}


//
// The cities that share in the group's resources: the owner's cities on a plot of the group.
// Stock found them by going through every plot of the group, which late in a game is a
// trade network of thousands of plots (roads, rivers, coast and ocean) for a dozen or two
// cities. They are now found from the owner's list of cities. A plot is in a group's list of
// plots exactly when its plot group is that group at every point where this is asked (a plot
// is added to the list before its group is set, and its group is cleared before it leaves
// the list, and the bonus counts change between the two), and a city is on its plot from just
// after it joins its owner's list until just before it leaves it, which is checked. The
// cities come in another order; a city's part (CvCity::changeNumBonuses()) only adds to the
// city's and its owner's counts, so the order does not change what they come to.
//
// PLOT_GROUP_BONUS_WALK: a global define that goes through the group's plots, as stock did.
// PLOT_GROUP_BONUS_VERIFY: a global define for profile builds; set, the plots are gone
// through as well and the calls that would reach other cities are counted.
//
static bool plotGroupBonusWalk()
{
	static int iWalk = -1;
	if (iWalk == -1)
	{
		iWalk = ((GC.getDefineINT("PLOT_GROUP_BONUS_WALK") != 0) ? 1 : 0);
	}
	return (iWalk != 0);
}

void CvPlotGroup::changeNumBonuses(BonusTypes eBonus, int iChange)
{
	CLLNode<XYCoords>* pPlotNode;
	CvCity* pCity;

	FAssertMsg(eBonus >= 0, "eBonus is expected to be non-negative (invalid Index)");
	FAssertMsg(eBonus < GC.getNumBonusInfos(), "eBonus is expected to be within maximum bounds (invalid Index)");

	if (iChange != 0)
	{
		m_paiNumBonuses[eBonus] = (m_paiNumBonuses[eBonus] + iChange);

		//FAssertMsg(m_paiNumBonuses[eBonus] >= 0, "m_paiNumBonuses[eBonus] is expected to be non-negative (invalid Index)"); XXX

		if (plotGroupBonusWalk())
		{
			pPlotNode = headPlotsNode();

			while (pPlotNode != NULL)
			{
				pCity = GC.getMapINLINE().plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY)->getPlotCity();

				if (pCity != NULL)
				{
					if (pCity->getOwnerINLINE() == getOwnerINLINE())
					{
						pCity->changeNumBonuses(eBonus, iChange);
					}
				}

				pPlotNode = nextPlotsNode(pPlotNode);
			}
			return;
		}

		CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
		int iLoop;

#ifdef BRIDGED_PROFILE
		static int iVerify = -1;
		if (iVerify == -1)
		{
			iVerify = ((GC.getDefineINT("PLOT_GROUP_BONUS_VERIFY") != 0) ? 1 : 0);
		}
		if (iVerify != 0)
		{
			static BridgedProfileSample aVerify[2] = { { "plot group bonus verify: same cities" }, { "plot group bonus verify: CITIES DIFFER" } };
			std::vector<CvCity*> apWalked;
			std::vector<CvCity*> apListed;

			for (pPlotNode = headPlotsNode(); pPlotNode != NULL; pPlotNode = nextPlotsNode(pPlotNode))
			{
				pCity = GC.getMapINLINE().plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY)->getPlotCity();

				if ((pCity != NULL) && (pCity->getOwnerINLINE() == getOwnerINLINE()))
				{
					apWalked.push_back(pCity);
				}
			}
			for (pCity = kOwner.firstCity(&iLoop); pCity != NULL; pCity = kOwner.nextCity(&iLoop))
			{
				if ((pCity->plot()->getPlotCity() == pCity) && (pCity->plot()->getPlotGroup(getOwnerINLINE()) == this))
				{
					apListed.push_back(pCity);
				}
			}
			std::sort(apWalked.begin(), apWalked.end());
			std::sort(apListed.begin(), apListed.end());
			bridgedProfileAdd(&aVerify[(apWalked == apListed) ? 0 : 1], 0);
		}
#endif

		for (pCity = kOwner.firstCity(&iLoop); pCity != NULL; pCity = kOwner.nextCity(&iLoop))
		{
			CvPlot* pCityPlot = pCity->plot();

			if ((pCityPlot->getPlotCity() == pCity) && (pCityPlot->getPlotGroup(getOwnerINLINE()) == this))
			{
				pCity->changeNumBonuses(eBonus, iChange);
			}
		}
	}
}


void CvPlotGroup::insertAtEndPlots(XYCoords xy)
{
	m_plots.insertAtEnd(xy);
}


CLLNode<XYCoords>* CvPlotGroup::deletePlotsNode(CLLNode<XYCoords>* pNode)
{
	CLLNode<XYCoords>* pPlotNode;

	pPlotNode = m_plots.deleteNode(pNode);

	if (getLengthPlots() == 0)
	{
		GET_PLAYER(getOwnerINLINE()).deletePlotGroup(getID());
	}

  return pPlotNode;
}


CLLNode<XYCoords>* CvPlotGroup::nextPlotsNode(CLLNode<XYCoords>* pNode)
{
	return m_plots.next(pNode);
}


int CvPlotGroup::getLengthPlots()
{
	return m_plots.getLength();
}


CLLNode<XYCoords>* CvPlotGroup::headPlotsNode()
{
	return m_plots.head();
}


void CvPlotGroup::read(FDataStreamBase* pStream)
{
	// Init saved data
	reset();

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(&m_iID);

	pStream->Read((int*)&m_eOwner);

	FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated in CvPlotGroup::read");
	pStream->Read(GC.getNumBonusInfos(), m_paiNumBonuses);

	m_plots.Read(pStream);
}


void CvPlotGroup::write(FDataStreamBase* pStream)
{
	uint uiFlag=0;
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(m_iID);

	pStream->Write(m_eOwner);

	FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated in CvPlotGroup::write");
	pStream->Write(GC.getNumBonusInfos(), m_paiNumBonuses);

	m_plots.Write(pStream);
}
