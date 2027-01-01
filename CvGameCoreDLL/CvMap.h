#pragma once

#ifndef CIV4_MAP_H
#define CIV4_MAP_H

//
//	FILE:	 CvMap.h
//	AUTHOR:  Soren Johnson
//	PURPOSE: Game map class
//-----------------------------------------------------------------------------
//	Copyright (c) 2004 Firaxis Games, Inc. All rights reserved.
//-----------------------------------------------------------------------------
//


#include "CvArea.h"
#include "CvPlot.h"
#include "BridgedThreads.h"


class FAStar;
class CvPlotGroup;


inline int coordRange(int iCoord, int iRange, bool bWrap)
{
	if (bWrap)
	{
		if (iRange != 0)
		{
			if (iCoord < 0 )
			{
				return (iRange + (iCoord % iRange));
			}
			else if (iCoord >= iRange)
			{
				return (iCoord % iRange);
			}
		}
	}

	return iCoord;
}


//
// holds initialization info
//
struct CvMapInitData
{
	int m_iGridW;						// in game plots
	int m_iGridH;						// in game plots
	int m_iTopLatitude;
	int m_iBottomLatitude;

	bool m_bWrapX;
	bool m_bWrapY;

	CvMapInitData(int iGridW=0, int iGridH=0, int iTopLatitude=90, int iBottomLatitude=-90, bool bWrapX=false, bool bWrapY=false) :
		m_iGridH(iGridH),m_iGridW(iGridW),m_iTopLatitude(iTopLatitude),m_iBottomLatitude(iBottomLatitude),m_bWrapY(bWrapY),m_bWrapX(bWrapX)
	{ }
};


//
// CvMap
//
class CvSelectionGroup;
class CvMap
{

	friend class CyMap;

public:

	DllExport CvMap();
	DllExport virtual ~CvMap();

	DllExport void init(CvMapInitData* pInitData=NULL);
	DllExport void setupGraphical();
	DllExport void reset(CvMapInitData* pInitData);

protected:

	void uninit();
	void setup();

public:

	DllExport void erasePlots();																			// Exposed to Python
	void setRevealedPlots(TeamTypes eTeam, bool bNewValue, bool bTerrainOnly = false);		// Exposed to Python
	void setAllPlotTypes(PlotTypes ePlotType);												// Exposed to Python

	void doTurn();																			

	DllExport void updateFlagSymbols();

	DllExport void updateFog();
	DllExport void updateVisibility();																// Exposed to Python
	DllExport void updateSymbolVisibility();
	void updateSymbols();

	// Layouts of cities and plots out of the active team's sight, or in it and off the screen,
	// are made a few at a time.
	bool isStockLayoutUpdates() const;		// the STOCK_LAYOUT_UPDATES define: do as stock does
	bool isLayoutAtOnce(const CvPlot* pPlot) const;
	bool isNearCamera(const CvPlot* pPlot) const;
	bool isInCameraRange(const CvPlot* pPlot, bool bGlobeView) const;
	void getCameraRange(int& iRangeX, int& iRangeY) const;
	bool takeLayoutUpdate(bool bCity) const;
	void resetLayoutUpdates();
#ifdef BRIDGED_PROFILE
	void countLayoutMade(const CvPlot* pPlot, bool bCity) const;
#endif

	// Yield and route symbols asked for while CvGame::update() runs are made once, when it
	// is about to give the exe the screen back: see CvPlot::updateSymbols().
	bool isStockSymbolUpdates() const;		// the STOCK_SYMBOL_UPDATES define: do as stock does
	bool isAnyRevealedGoody(TeamTypes eTeam) const;	// false only if the team knows of no goody hut on the map
	void changeRevealedGoodyPlots(TeamTypes eTeam, int iChange);
	void setSymbolsDeferred(bool bNewValue)	{ m_bSymbolsDeferred = bNewValue; }
	bool isSymbolsDeferred() const			{ return m_bSymbolsDeferred; }
	void setSymbolsDirty()					{ m_bSymbolsDirty = true; }
	void setSymbolsStale()					{ m_bSymbolsStale = true; }
	void updateDeferredSymbols();

	// Terrain and trees that changed while CvGame::update() ran and are to be redrawn by the
	// exe later: see CvMap::redrawWaiting().
	bool isRedrawsHeld() const;
	void holdTerrainRedraw(CvPlot* pPlot);
	void holdTreeRedraw(CvPlot* pPlot);
	void redrawWaiting(bool bFrame);
	void redrawBeforeFrame()
	{
		if (!m_bSymbolsDeferred)
		{
			if (m_bRedrawsWaiting)
			{
				redrawWaiting(true);
			}
			if (m_bSymbolsDirty)
			{
				updateSymbolsNearCamera();
			}
		}
	}
	void updateSymbolsNearCamera();
	DllExport void updateMinimapColor();															// Exposed to Python
	void updateSight(bool bIncrement);
	void updateIrrigated();
	DllExport void updateCenterUnit();
	void updateWorkingCity();
	void updateMinOriginalStartDist(CvArea* pArea);										// Exposed to Python
	void updateYield();

	void verifyUnitValidPlot();

	void combinePlotGroups(PlayerTypes ePlayer, CvPlotGroup* pPlotGroup1, CvPlotGroup* pPlotGroup2, const CvPlot* pPlot1 = NULL, const CvPlot* pPlot2 = NULL);

	CvPlot* syncRandPlot(int iFlags = 0, int iArea = -1, int iMinUnitDistance = -1, int iTimeout = 100);// Exposed to Python 

	DllExport CvCity* findCity(int iX, int iY, PlayerTypes eOwner = NO_PLAYER, TeamTypes eTeam = NO_TEAM, bool bSameArea = true, bool bCoastalOnly = false, TeamTypes eTeamAtWarWith = NO_TEAM, DirectionTypes eDirection = NO_DIRECTION, CvCity* pSkipCity = NULL);	// Exposed to Python
	DllExport CvSelectionGroup* findSelectionGroup(int iX, int iY, PlayerTypes eOwner = NO_PLAYER, bool bReadyToSelect = false, bool bWorkers = false);				// Exposed to Python

	CvArea* findBiggestArea(bool bWater);																						// Exposed to Python

	int getMapFractalFlags();																												// Exposed to Python
	bool findWater(CvPlot* pPlot, int iRange, bool bFreshWater);										// Exposed to Python

	DllExport bool isPlot(int iX, int iY) const;																		// Exposed to Python
#ifdef _USRDLL
	inline int isPlotINLINE(int iX, int iY) const
	{
		return ((iX >= 0) && (iX < getGridWidthINLINE()) && (iY >= 0) && (iY < getGridHeightINLINE()));
	}
#endif
	DllExport int numPlots() const; 																								// Exposed to Python
#ifdef _USRDLL
	inline int numPlotsINLINE() const
	{
		return getGridWidthINLINE() * getGridHeightINLINE();
	}
#endif
	DllExport int plotNum(int iX, int iY) const;																		// Exposed to Python
#ifdef _USRDLL
	inline int plotNumINLINE(int iX, int iY) const
	{
		return ((iY * getGridWidthINLINE()) + iX);
	}
#endif
	int plotX(int iIndex) const;																										// Exposed to Python
	int plotY(int iIndex) const;																										// Exposed to Python

	DllExport int pointXToPlotX(float fX);
	DllExport float plotXToPointX(int iX);

	DllExport int pointYToPlotY(float fY);
	DllExport float plotYToPointY(int iY);

	float getWidthCoords();
	float getHeightCoords();

	int maxPlotDistance();																								// Exposed to Python
	int maxStepDistance();																								// Exposed to Python

	DllExport int getGridWidth() const;																		// Exposed to Python
#ifdef _USRDLL
	inline int getGridWidthINLINE() const
	{
		return m_iGridWidth;
	}
#endif
	DllExport int getGridHeight() const;																	// Exposed to Python
#ifdef _USRDLL
	inline int getGridHeightINLINE() const
	{
		return m_iGridHeight;
	}
#endif
	DllExport int getLandPlots();																					// Exposed to Python
	void changeLandPlots(int iChange);

	DllExport int getOwnedPlots();																				// Exposed to Python
	void changeOwnedPlots(int iChange);

	int getTopLatitude();																									// Exposed to Python
	int getBottomLatitude();																							// Exposed to Python

	int getNextRiverID();																									// Exposed to Python
	void incrementNextRiverID();																					// Exposed to Python

	DllExport bool isWrapX();																							// Exposed to Python
#ifdef _USRDLL
	inline bool isWrapXINLINE() const
	{
		return m_bWrapX;
	}
#endif
	DllExport bool isWrapY();																							// Exposed to Python
#ifdef _USRDLL
	inline bool isWrapYINLINE() const
	{
		return m_bWrapY;
	}
#endif
	DllExport bool isWrap();
#ifdef _USRDLL
	inline bool isWrapINLINE() const
	{
		return m_bWrapX || m_bWrapY;
	}
#endif
	DllExport WorldSizeTypes getWorldSize();															// Exposed to Python
	DllExport ClimateTypes getClimate();																	// Exposed to Python
	DllExport SeaLevelTypes getSeaLevel();																// Exposed to Python

	DllExport int getNumCustomMapOptions();
	DllExport CustomMapOptionTypes getCustomMapOption(int iOption);				// Exposed to Python

	int getNumBonuses(BonusTypes eIndex);																	// Exposed to Python
	void changeNumBonuses(BonusTypes eIndex, int iChange);

	int getNumBonusesOnLand(BonusTypes eIndex);														// Exposed to Python
	void changeNumBonusesOnLand(BonusTypes eIndex, int iChange);

	DllExport CvPlot* plotByIndex(int iIndex) const;											// Exposed to Python
#ifdef _USRDLL
	inline CvPlot* plotByIndexINLINE(int iIndex) const
	{
		return (((iIndex >= 0) && (iIndex < (getGridWidthINLINE() * getGridHeightINLINE()))) ? &(m_pMapPlots[iIndex]) : NULL);
	}
#endif
	DllExport CvPlot* plot(int iX, int iY) const;													// Exposed to Python
#ifdef _USRDLL
	__forceinline CvPlot* plotINLINE(int iX, int iY) const
	{
		if ((iX == INVALID_PLOT_COORD) || (iY == INVALID_PLOT_COORD))
		{
			return NULL;
		}
		int iMapX = coordRange(iX, getGridWidthINLINE(), isWrapXINLINE());
		int iMapY = coordRange(iY, getGridHeightINLINE(), isWrapYINLINE());
		return ((isPlotINLINE(iMapX, iMapY)) ? &(m_pMapPlots[plotNumINLINE(iMapX, iMapY)]) : NULL);
	}
	__forceinline CvPlot* plotSorenINLINE(int iX, int iY) const
	{
		if ((iX == INVALID_PLOT_COORD) || (iY == INVALID_PLOT_COORD))
		{
			return NULL;
		}
		return &(m_pMapPlots[plotNumINLINE(iX, iY)]);
	}
#endif
	DllExport CvPlot* pointToPlot(float fX, float fY);

	int getIndexAfterLastArea();														// Exposed to Python
	DllExport int getNumAreas();														// Exposed to Python
	DllExport int getNumLandAreas();
	CvArea* getArea(int iID);																// Exposed to Python
	CvArea* addArea();
	void deleteArea(int iID);
	// iteration
	CvArea* firstArea(int *pIterIdx, bool bRev=false);								// Exposed to Python
	CvArea* nextArea(int *pIterIdx, bool bRev=false);									// Exposed to Python

	void recalculateAreas();																		// Exposed to Python

	void resetPathDistance();																		// Exposed to Python
	int calculatePathDistance(CvPlot *pSource, CvPlot *pDest);	// Exposed to Python

	// Serialization:
	DllExport virtual void read(FDataStreamBase* pStream);
	DllExport virtual void write(FDataStreamBase* pStream);

	void rebuild(int iGridW, int iGridH, int iTopLatitude, int iBottomLatitude, bool bWrapX, bool bWrapY, WorldSizeTypes eWorldSize, ClimateTypes eClimate, SeaLevelTypes eSeaLevel, int iNumCustomMapOptions, CustomMapOptionTypes * eCustomMapOptions);		// Exposed to Python

	// Which teams have attacking units or territory where: see the team index in CvMap.cpp
	bool isTeamAttackerNear(const CvPlot* pPlot, int iRange, unsigned long long uiTeams, bool bTestMoves) const;
	// True if no unit of any of these teams is on the plot. False says nothing.
	bool isNoUnitOfTeams(const CvPlot* pPlot, unsigned long long uiTeams) const;
	// The plots of the square within iRange of a plot that can matter to a search: see CvMap.cpp
	bool getRangePlots(int iX, int iY, int iRange, unsigned long long uiOwnerTeams, unsigned long long uiUnitTeams, bool bCities, std::vector<CvPlot*>& apPlots) const;
	void getTeamOwnedPlots(TeamTypes eTeam, std::vector<CvPlot*>& apPlots) const;
	bool isTeamBorderNear(const CvPlot* pPlot, int iRange, unsigned long long uiTeams) const;
	void changeBlockUnits(int iX, int iY, TeamTypes eTeam, int iChange);
	void changeBlockOwnedPlots(int iX, int iY, TeamTypes eTeam, int iChange);
	void updatePlotTeams(const CvPlot* pPlot);
	void setTeamIndexDirty();

	// Every plot with a unit of any kind on it, for counts of units that used to look at every
	// plot of the map. With bAnyOwner false, the plots of a block are left out unless a team of
	// uiOwnerTeams owns a plot in it, so no plot those teams own is missed. The order is by
	// block, not by plot index.
	void getPlotsWithUnits(unsigned long long uiOwnerTeams, bool bAnyOwner, std::vector<CvPlot*>& apPlots) const;
	void changeBlockAllUnits(int iX, int iY, int iChange);

	// Seas: see updateSeas() in CvMap.cpp. Not saved.
	void seaReachChanged() { m_bSeasDirty = true; }
	bool isSeaReachApart(const CvPlot* pFromPlot, const CvPlot* pToPlot);
	int getNumSeas();

	// The indices of the plots with a bonus on them, whether or not anyone can see it, in plot
	// index order: all of them, or those with one bonus. Worked out again for the whole map
	// after any plot's bonus changes (CvPlot::setBonusType) or a game is loaded. A list stays
	// valid until the next bonus change.
	const std::vector<int>& getBonusPlotIndices() const;
	const std::vector<int>& getBonusPlotIndices(BonusTypes eBonus) const;
	void setBonusPlotsDirty() { m_bBonusPlotsDirty = true; }

	// MAP_COUNTS_VERIFY, a global define for profile builds: the counts taken from the lists
	// above are also taken the stock way, over the whole map. False in other builds.
	bool isMapCountsVerify() const;

	// The indices of the plots in an area, in plot index order, for scans that only want the
	// plots of one area (a land unit's AI looking for a plot it can reach). Worked out again
	// for the whole map after any plot changes area (CvPlot::setArea) or a game is loaded.
	// Empty for an area with no plots. The list stays valid until the next area change.
	const std::vector<int>& getAreaPlotIndices(int iArea) const;
	void setAreaPlotsDirty() { m_bAreaPlotsDirty = true; }

	// For CvPlot::isCoastalLand(): per plot index, the tiles of the largest water area with a
	// plot beside that plot, or COAST_NO_WATER. Made again for the whole map, when next asked
	// for, after a plot changes area or plot type or an area's tile count changes. NULL when
	// it cannot be made now (a burst's thread found it out of date, or the areas are being
	// made) or COASTAL_LAND_STOCK=1, a global define, is set: the caller then looks at the
	// neighbours as before.
	enum { COAST_NO_WATER = -0x7fffffff - 1 };
	const int* getCoastWaterTiles() const;
	void setCoastDirty() { m_bCoastDirty = true; }

	// The exe's step finder, when its path is wanted and not only its length: the same
	// search calculatePathDistance() asks for, left in GC.getStepFinder() for the caller to
	// read. Every request for the step finder goes through here, calculatePathDistance() or
	// resetPathDistance(): see calculatePathDistance() in CvMap.cpp for why.
	bool generateStepPath(CvPlot* pSource, CvPlot* pDest);
	// A plot's area or whether it can be entered has changed: the kept step distances are
	// no longer good. See calculatePathDistance() in CvMap.cpp.
	void stepDistancesChanged() { m_uiStepGeneration++; }

	// Whether a route of this type has been on some plot since the game was started or loaded.
	// Never cleared during a game, so a path can use no route that is not seen. For bounds on
	// how far a unit can move in a turn: see CvUnitAI::AI_maxStepsPerTurn().
	bool isRouteSeen(RouteTypes eRoute) const { return ((eRoute >= 32) || (((m_uiRoutesSeen >> eRoute) & 1) != 0)); }
	// Whether one of them was on a water plot, which the stock rules never allow but a
	// script or a mod can do. Without one a ship never moves along a route: see
	// CvUnit::isRouteMovePossible().
	bool isWaterRouteSeen() const { return m_bWaterRouteSeen; }
	void noteRoute(RouteTypes eRoute, bool bWater)
	{
		if (eRoute != NO_ROUTE)
		{
			if ((eRoute >= 0) && (eRoute < 32))
			{
				m_uiRoutesSeen |= (1u << eRoute);
			}
			if (bWater)
			{
				m_bWaterRouteSeen = true;
			}
		}
	}

	// City-site scores kept by the players: which plots need another look, a bit per player.
	// See CvPlayerAI::AI_refreshFoundValues().
	void foundValuesChanged(const CvPlot* pPlot, int iScoreRange, int iDeadlockRange);
	void setFoundValuesAllDirty();
	void setFoundValuesDirty(PlayerTypes ePlayer);
	void setFoundValuesDirtyInArea(PlayerTypes ePlayer, int iArea);
	void ensureFoundValueDirtyBits();
	bool isFoundValueScoreDirty(int iPlot, PlayerTypes ePlayer) const { return (((m_aiFoundScoreDirty[iPlot] >> ePlayer) & 1) != 0); }
	bool isFoundValueDeadlockDirty(int iPlot, PlayerTypes ePlayer) const { return (((m_aiFoundDeadlockDirty[iPlot] >> ePlayer) & 1) != 0); }
	// During a burst several players' sweeps clear their bits in the same words at once
	// (BridgedThreads.h), so the clear is then an atomic one.
	void clearFoundValueDirty(int iPlot, PlayerTypes ePlayer)
	{
		if (BridgedThreads::g_lBurstActive != 0)
		{
			__atomic_fetch_and(&m_aiFoundScoreDirty[iPlot], ~(1ULL << ePlayer), __ATOMIC_RELAXED);
			__atomic_fetch_and(&m_aiFoundDeadlockDirty[iPlot], ~(1ULL << ePlayer), __ATOMIC_RELAXED);
		}
		else
		{
			m_aiFoundScoreDirty[iPlot] &= ~(1ULL << ePlayer);
			m_aiFoundDeadlockDirty[iPlot] &= ~(1ULL << ePlayer);
		}
	}
protected:

	std::vector<int> m_aiSea;	// by plot index: the plot's sea, or -1
	int m_iNumSeas;
	bool m_bSeasDirty;
	void updateSeas();

	int m_iGridWidth;
	int m_iGridHeight;
	int m_iLandPlots;
	int m_iOwnedPlots;
	int m_iTopLatitude;
	int m_iBottomLatitude;
	int m_iNextRiverID;

	bool m_bWrapX;
	bool m_bWrapY;

	int* m_paiNumBonus;
	int* m_paiNumBonusOnLand;

	CvPlot* m_pMapPlots;

	FFreeListTrashArray<CvArea> m_areas;
	enum { TEAM_BLOCK_SHIFT = 3 };										// blocks of 8 x 8 plots
	enum { TEAM_REACH_WORDS = 4 };										// reach of 1, 2, 3 and 4 or more plots
	enum { TEAM_INDEX_MAX_RANGE = 12 };									// beyond this the questions are not answered from the index
	std::vector<unsigned long long> m_aiFoundScoreDirty;		// per plot, a bit per player: score it again
	std::vector<unsigned long long> m_aiFoundDeadlockDirty;	// per plot, a bit per player: count its deadlocked bonuses again
	mutable bool m_bTeamIndexDirty;
	mutable int m_iTeamBlocksWide;
	mutable std::vector<unsigned short> m_aiBlockTeamUnits;				// per block and team: attacking units there
	mutable std::vector<unsigned short> m_aiBlockTeamOwnedPlots;		// per block and team: plots owned there
	mutable std::vector<unsigned short> m_aiBlockAllUnits;				// per block: units of any kind there
	mutable std::vector<unsigned long long> m_aiBlockUnitTeams;			// per block: a bit for each team with such a unit
	mutable std::vector<unsigned long long> m_aiBlockOwnerTeams;		// per block: a bit for each team owning a plot
	mutable std::vector<unsigned long long> m_aiPlotUnitTeams;			// per plot: as for the blocks
	mutable std::vector<unsigned long long> m_aiPlotOwnerTeams;
	mutable std::vector<unsigned long long> m_aiPlotAllTeams;			// per plot: a bit for each team with a unit of any kind there, and the barbarians' for a unit that is always hostile
	mutable std::vector<unsigned long long> m_aiPlotReachTeams;			// per plot, TEAM_REACH_WORDS words: teams with such a unit that reaches that far

	mutable bool m_bAreaPlotsDirty;
	unsigned int m_uiRoutesSeen;	// a bit per route type: see isRouteSeen()
	bool m_bWaterRouteSeen;			// see isWaterRouteSeen()
	mutable std::map<int, std::vector<int> > m_aaiAreaPlots;	// by area ID: see getAreaPlotIndices()
	mutable bool m_bBonusPlotsDirty;
	mutable std::vector<int> m_aiBonusPlots;					// see getBonusPlotIndices()
	mutable std::vector<std::vector<int> > m_aaiBonusPlots;	// by bonus type

	mutable bool m_bCoastDirty;
	mutable std::vector<int> m_aiCoastWaterTiles;	// see getCoastWaterTiles()

	// Step distances kept between requests: see calculatePathDistance() in CvMap.cpp.
	struct StepRun
	{
		StepRun() : uiLastUse(0) {}
		std::vector<int> aiDests;		// the destinations asked for from one start, in order
		std::vector<int> aiDistances;	// what the exe's step finder answered
		unsigned int uiLastUse;
	};
	enum { STEP_REQUESTS_MAX = 256 };		// the most requests of a run that are listed and kept
	enum { STEP_RUNS_PER_START = 4 };
	enum { STEP_STARTS_MAX = 4096 };
	std::map<int, std::vector<StepRun> > m_aaStepRuns;	// by start plot: the runs kept
	unsigned int m_uiStepRunsGeneration;		// m_uiStepGeneration when they were kept
	unsigned int m_uiStepGeneration;
	unsigned int m_uiStepUse;
	int m_iStepStockStart;						// plot the stock game's step finder last searched from, -1 after a reset
	std::vector<int> m_aiStepStockDests;		// the run under way: what it was asked for from there, in order,
	std::vector<int> m_aiStepStockDistances;	// and answered
	std::vector<StepRun>* m_paStepRuns;			// the kept runs from that plot
	int m_iStepRunFollowed;						// which of them the run under way has gone the way of, or -1
	bool m_bStepRunLive;						// the run under way has left the kept runs: the exe is asked
	bool m_bStepRunUnkept;						// and the run is no longer listed or kept
	bool m_bStepExeAsStock;						// the exe's step finder has made every search the stock game's has
	void noteStepStart(int iSource);
	void matchStockStepFinder(int iSource);
	void endStepRunKeeping();
	int findStepRun(int iDest) const;
	int askStepFinder(CvPlot* pSource, CvPlot* pDest);

	bool m_bSymbolsDeferred;		// CvGame::update() is running: keep symbol updates for its end
	mutable int m_iCityLayoutUpdates;	// layouts out of the active team's sight that the exe may still
	mutable int m_iPlotLayoutUpdates;	// make before the next call of CvGame::update(): see takeLayoutUpdate()
	bool m_bSymbolsDirty;			// some plot has a symbol update waiting
	bool m_bSymbolsStale;			// some plot's symbols were not made because nobody could see them
	int m_iSymbolsNext;				// the plot updateDeferredSymbols() starts from: see there
	const CvPlot* m_pSymbolsLookAt;	// where the camera was when updateSymbolsNearCamera() last looked

	// see redrawWaiting(); not saved
	std::vector<CvPlot*> m_apTerrainRedraws;
	std::vector<CvPlot*> m_apTreeRedraws;
	bool m_bRedrawsWaiting;			// one of the two has a plot in it
	bool m_bTreeRedrawsDue;			// the trees have waited long enough: a few are made before each frame
	int m_iTreeRedrawsTurn;			// the game turn the first of them began to wait
	const CvPlot* m_pRedrawLookAt;	// where the camera was when it was last asked
	DWORD m_uiRedrawTime;

	// see isAnyRevealedGoody(); not saved
	mutable int m_aiRevealedGoodyPlots[MAX_TEAMS];	// per team: the plots it takes to have a goody hut
	mutable bool m_bRevealedGoodyCounted;

	void rebuildTeamIndex() const;
	void rebuildBonusPlots() const;
	unsigned long long calculatePlotUnitTeams(const CvPlot* pPlot, unsigned long long* puiReachTeams, unsigned long long* puiAllTeams) const;
	void changeBlockTeamCount(std::vector<unsigned short>& aiCounts, std::vector<unsigned long long>& aiBlockTeams, int iX, int iY, TeamTypes eTeam, int iChange);
	bool isTeamInBlocks(const std::vector<unsigned long long>& aiBlockTeams, int iX, int iY, int iRange, unsigned long long uiTeams) const;
	void getWindowCoords(int iX, int iY, int iRange, int* aiMapX, int* aiRowStart) const;

	void calculateAreas();

};

#endif
