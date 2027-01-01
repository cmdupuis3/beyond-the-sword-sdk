//
//	FILE:	 CvMap.cpp
//	AUTHOR:  Soren Johnson
//	PURPOSE: Game map class
//-----------------------------------------------------------------------------
//	Copyright (c) 2004 Firaxis Games, Inc. All rights reserved.
//-----------------------------------------------------------------------------
//


#include "CvGameCoreDLL.h"
#include "CvShadow.h"
#include "CvMessageData.h"
#include "CvMap.h"
#include "CvCity.h"
#include "CvPlotGroup.h"
#include "CvGlobals.h"
#include "CvGameAI.h"
#include "CvPlayerAI.h"
#include "CvRandom.h"
#include "CvGameCoreUtils.h"
#include "CvFractal.h"
#include "CvPlot.h"
#include "CvGameCoreUtils.h"
#include "CvMap.h"
#include "CvMapGenerator.h"
#include "FAStarNode.h"
#include "CvInitCore.h"
#include "CvInfos.h"
#include "FProfiler.h"
#include "BridgedThreads.h"
#include "CyArgsList.h"

#include "CvDLLEngineIFaceBase.h"
#include "CvDLLInterfaceIFaceBase.h"
#include "CvDLLIniParserIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CvDLLPythonIFaceBase.h"

// Public Functions...

CvMap::CvMap()
{
	CvMapInitData defaultMapData;

	m_paiNumBonus = NULL;
	m_paiNumBonusOnLand = NULL;

	m_pMapPlots = NULL;
	m_bCoastDirty = true;

	m_uiStepGeneration = 1;
	m_uiStepRunsGeneration = 1;
	m_uiStepUse = 0;
	m_iStepStockStart = -1;
	m_paStepRuns = NULL;
	m_iStepRunFollowed = -1;
	m_bStepRunLive = false;
	m_bStepRunUnkept = false;
	m_bStepExeAsStock = true;

	reset(&defaultMapData);
}


CvMap::~CvMap()
{
	uninit();
}

// FUNCTION: init()
// Initializes the map.
// Parameters:
//	pInitInfo					- Optional init structure (used for WB load)
// Returns:
//	nothing.
void CvMap::init(CvMapInitData* pInitInfo/*=NULL*/)
{
	int iX, iY;

	PROFILE("CvMap::init");
	gDLL->logMemState( CvString::format("CvMap::init begin - world size=%s, climate=%s, sealevel=%s, num custom options=%6", 
		GC.getWorldInfo(GC.getInitCore().getWorldSize()).getDescription(), 
		GC.getClimateInfo(GC.getInitCore().getClimate()).getDescription(), 
		GC.getSeaLevelInfo(GC.getInitCore().getSeaLevel()).getDescription(),
		GC.getInitCore().getNumCustomMapOptions()).c_str() );

	gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "beforeInit");

	//--------------------------------
	// Init saved data
	reset(pInitInfo);

	//--------------------------------
	// Init containers
	m_areas.init();

	//--------------------------------
	// Init non-saved data
	setup();

	//--------------------------------
	// Init other game data
	gDLL->logMemState("CvMap before init plots");
	m_pMapPlots = new CvPlot[numPlotsINLINE()];
	for (iX = 0; iX < getGridWidthINLINE(); iX++)
	{
		gDLL->callUpdater();
		for (iY = 0; iY < getGridHeightINLINE(); iY++)
		{
			plotSorenINLINE(iX, iY)->init(iX, iY);
		}
	}
	calculateAreas();
	gDLL->logMemState("CvMap after init plots");
}


void CvMap::uninit()
{
	CvDecisionQueue::discardAll();	// the work ahead in the background, and what it kept, let go

	SAFE_DELETE_ARRAY(m_paiNumBonus);
	SAFE_DELETE_ARRAY(m_paiNumBonusOnLand);

	m_apTerrainRedraws.clear();		// see redrawWaiting()
	m_apTreeRedraws.clear();
	m_bRedrawsWaiting = false;

	SAFE_DELETE_ARRAY(m_pMapPlots);
	m_bCoastDirty = true;

	m_areas.uninit();
}

// FUNCTION: reset()
// Initializes data members that are serialized.
void CvMap::reset(CvMapInitData* pInitInfo)
{
	int iI;

	//--------------------------------
	// Uninit class
	uninit();
	m_bSeasDirty = true;
	m_iNumSeas = 0;
	m_aiSea.clear();
	m_bSymbolsDeferred = false;
	m_bSymbolsDirty = false;
	m_bSymbolsStale = false;
	m_iSymbolsNext = 0;
	m_pSymbolsLookAt = NULL;
	m_bTreeRedrawsDue = false;
	m_iTreeRedrawsTurn = 0;
	m_pRedrawLookAt = NULL;
	m_uiRedrawTime = 0;
	m_bRevealedGoodyCounted = false;
	m_iCityLayoutUpdates = 0;
	m_iPlotLayoutUpdates = 0;
	m_bTeamIndexDirty = true;
	m_bAreaPlotsDirty = true;
	m_bBonusPlotsDirty = true;
	m_uiRoutesSeen = 0;
	m_bWaterRouteSeen = false;
	setFoundValuesAllDirty();
	// another map: plot indices mean other plots (see calculatePathDistance())
	stepDistancesChanged();
	m_iStepStockStart = -1;
	m_aiStepStockDests.clear();
	m_aiStepStockDistances.clear();
	m_paStepRuns = NULL;
	m_iStepRunFollowed = -1;
	m_bStepRunLive = false;
	m_bStepRunUnkept = false;

	//
	// set grid size
	// initially set in terrain cell units
	//
	m_iGridWidth = (GC.getInitCore().getWorldSize() != NO_WORLDSIZE) ? GC.getWorldInfo(GC.getInitCore().getWorldSize()).getGridWidth (): 0;	//todotw:tcells wide
	m_iGridHeight = (GC.getInitCore().getWorldSize() != NO_WORLDSIZE) ? GC.getWorldInfo(GC.getInitCore().getWorldSize()).getGridHeight (): 0;

	// allow grid size override
	if (pInitInfo)
	{
		m_iGridWidth	= pInitInfo->m_iGridW;
		m_iGridHeight	= pInitInfo->m_iGridH;
	}
	else
	{
		// check map script for grid size override
		if (GC.getInitCore().getWorldSize() != NO_WORLDSIZE)
		{
			std::vector<int> out;
			CyArgsList argsList;
			argsList.add(GC.getInitCore().getWorldSize());
			bool ok = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getGridSize", argsList.makeFunctionArgs(), &out);

			if (ok && !gDLL->getPythonIFace()->pythonUsingDefaultImpl() && out.size() == 2)
			{
				m_iGridWidth = out[0];
				m_iGridHeight = out[1];
				FAssertMsg(m_iGridWidth > 0 && m_iGridHeight > 0, "the width and height returned by python getGridSize() must be positive");
			}
		}

		// convert to plot dimensions
		if (GC.getNumLandscapeInfos() > 0)
		{
			m_iGridWidth *= GC.getLandscapeInfo(GC.getActiveLandscapeID()).getPlotsPerCellX();
			m_iGridHeight *= GC.getLandscapeInfo(GC.getActiveLandscapeID()).getPlotsPerCellY();
		}
	}

	m_iLandPlots = 0;
	m_iOwnedPlots = 0;

	if (pInitInfo)
	{
		m_iTopLatitude = pInitInfo->m_iTopLatitude;
		m_iBottomLatitude = pInitInfo->m_iBottomLatitude;
	}
	else
	{
		// Check map script for latitude override (map script beats ini file)

		long resultTop = -1, resultBottom = -1;
		bool okX = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getTopLatitude", NULL, &resultTop);
		bool overrideX = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();
		bool okY = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getBottomLatitude", NULL, &resultBottom);
		bool overrideY = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();

		if (okX && okY && overrideX && overrideY && resultTop != -1 && resultBottom != -1)
		{
			m_iTopLatitude = resultTop;
			m_iBottomLatitude = resultBottom;
		}
	}

	m_iTopLatitude = std::min(m_iTopLatitude, 90);
	m_iTopLatitude = std::max(m_iTopLatitude, -90);
	m_iBottomLatitude = std::min(m_iBottomLatitude, 90);
	m_iBottomLatitude = std::max(m_iBottomLatitude, -90);

	m_iNextRiverID = 0;

	//
	// set wrapping
	//
	m_bWrapX = true;
	m_bWrapY = false;
	if (pInitInfo)
	{
		m_bWrapX = pInitInfo->m_bWrapX;
		m_bWrapY = pInitInfo->m_bWrapY;
	}
	else
	{
		// Check map script for wrap override (map script beats ini file)

		long resultX = -1, resultY = -1;
		bool okX = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getWrapX", NULL, &resultX);
		bool overrideX = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();
		bool okY = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getWrapY", NULL, &resultY);
		bool overrideY = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();

		if (okX && okY && overrideX && overrideY && resultX != -1 && resultY != -1)
		{
			m_bWrapX = (resultX != 0);
			m_bWrapY = (resultY != 0);
		}
	}

	if (GC.getNumBonusInfos())
	{
		FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated in CvMap::reset");
		FAssertMsg(m_paiNumBonus==NULL, "mem leak m_paiNumBonus");
		m_paiNumBonus = new int[GC.getNumBonusInfos()];
		FAssertMsg(m_paiNumBonusOnLand==NULL, "mem leak m_paiNumBonusOnLand");
		m_paiNumBonusOnLand = new int[GC.getNumBonusInfos()];
		for (iI = 0; iI < GC.getNumBonusInfos(); iI++)
		{
			m_paiNumBonus[iI] = 0;
			m_paiNumBonusOnLand[iI] = 0;
		}
	}

	m_areas.removeAll();
}


// FUNCTION: setup()
// Initializes all data that is not serialized but needs to be initialized after loading.
void CvMap::setup()
{
	PROFILE("CvMap::setup");

	gDLL->getFAStarIFace()->Initialize(&GC.getPathFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), pathDestValid, pathHeuristic, pathCost, pathValid, pathAdd, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getInterfacePathFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), pathDestValid, pathHeuristic, pathCost, pathValid, pathAdd, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getStepFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), stepDestValid, stepHeuristic, stepCost, stepValid, stepAdd, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getRouteFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, routeValid, NULL, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getBorderFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, borderValid, NULL, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getAreaFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, areaValid, NULL, joinArea, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getPlotGroupFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, plotGroupValid, NULL, countPlotGroup, NULL);

	// The K-Mod pathfinder (CvSelectionGroup::path_finder) sizes itself to the map when it is
	// next used. Anything it has kept is from the map this one replaces.
	CvSelectionGroup::dropPathSearch();
}


//////////////////////////////////////
// graphical only setup
//////////////////////////////////////
void CvMap::setupGraphical()
{
	if (!GC.IsGraphicsInitialized())
		return;

	if (m_pMapPlots != NULL)
	{
		int iI;
		for (iI = 0; iI < numPlotsINLINE(); iI++)
		{
			gDLL->callUpdater();	// allow windows msgs to update
			plotByIndexINLINE(iI)->setupGraphical();
		}
	}
}


void CvMap::erasePlots()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->erase();
	}
}


void CvMap::setRevealedPlots(TeamTypes eTeam, bool bNewValue, bool bTerrainOnly)
{
	PROFILE_FUNC();

	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->setRevealed(eTeam, bNewValue, bTerrainOnly, NO_TEAM, false);
	}

	GC.getGameINLINE().updatePlotGroups();
}


void CvMap::setAllPlotTypes(PlotTypes ePlotType)
{
	//float startTime = (float) timeGetTime();

	for(int i=0;i<numPlotsINLINE();i++)
	{
		plotByIndexINLINE(i)->setPlotType(ePlotType, false, false);
	}

	recalculateAreas();

	//rebuild landscape
	gDLL->getEngineIFace()->RebuildAllPlots();

	//mark minimap as dirty
	gDLL->getEngineIFace()->SetDirty(MinimapTexture_DIRTY_BIT, true);
	gDLL->getEngineIFace()->SetDirty(GlobeTexture_DIRTY_BIT, true);
	
	//float endTime = (float) timeGetTime();
	//OutputDebugString(CvString::format("[Jason] setAllPlotTypes: %f\n", endTime - startTime).c_str());
}


// XXX generalize these funcs? (macro?)
void CvMap::doTurn()
{
	PROFILE("CvMap::doTurn()")

	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->doTurn();
	}
}


void CvMap::updateFlagSymbols()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		pLoopPlot = plotByIndexINLINE(iI);

		if (pLoopPlot->isFlagDirty())
		{
			pLoopPlot->updateFlagSymbol();
			pLoopPlot->setFlagDirty(false);
		}
	}
}


void CvMap::updateFog()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateFog();
	}
}


void CvMap::updateVisibility()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateVisibility();
	}
}


void CvMap::updateSymbolVisibility()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateSymbolVisibility();
	}
}


void CvMap::updateSymbols()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateSymbols();
	}
}


bool CvMap::isStockLayoutUpdates() const
{
	static int iStock = -1;

	if (iStock == -1)
	{
		iStock = ((GC.getDefineINT("STOCK_LAYOUT_UPDATES") != 0) ? 1 : 0);
	}

	return (iStock != 0);
}


//
// Before it draws, the exe asks every city and every plot whether its layout has to be made
// anew (the buildings and houses of a city, the improvement and bonus of a plot), and makes
// all of those that say yes in that one frame. After a round of AI turns that is most cities
// and many plots, and the frame takes from a tenth of a second on a small map to over a
// second on a huge one late in the game: about three quarters of the time the exe keeps
// between two calls of CvGame::update().
//
// A city or plot the active team can see and that is on the screen or near it says yes at
// once, as before (isLayoutAtOnce()). One it cannot see (in the fog, where the layout is
// drawn as it was last made), or can see but is not looking at, says yes only while this
// allowance lasts, a few for each call of CvGame::update(); the rest stay marked and are
// asked again in the next frames. So their layouts are brought up to date over the next
// seconds, during the player's own turn, and no frame has to make them all.
// STOCK_LAYOUT_UPDATES=1 has everything say yes at once.
//
static const int CITY_LAYOUT_UPDATES_PER_CALL = 2;
static const int PLOT_LAYOUT_UPDATES_PER_CALL = 16;

bool CvMap::takeLayoutUpdate(bool bCity) const
{
	int& iLeft = (bCity ? m_iCityLayoutUpdates : m_iPlotLayoutUpdates);

	if (iLeft <= 0)
	{
		return false;
	}

	iLeft--;

	return true;
}


// Called at the end of CvGame::update().
void CvMap::resetLayoutUpdates()
{
	m_iCityLayoutUpdates = CITY_LAYOUT_UPDATES_PER_CALL;
	m_iPlotLayoutUpdates = PLOT_LAYOUT_UPDATES_PER_CALL;
}


//
// Whether the layout of a city or plot there is made as soon as the exe asks. It is when the
// active team can see the plot and the plot is on the screen or near it. The player's own
// land is always in their sight and most of it is off the screen, so after a round of turns
// many of the layouts in sight are ones the player is not looking at. Those wait for
// their turn with the ones in the fog (takeLayoutUpdate()), and are made at once when the
// camera comes to them: the exe asks again before every frame.
// LAYOUTS_IN_SIGHT_AT_ONCE=1 makes everything in sight at once, as before.
//
// One in the fog near the camera is made at once as well, if the active team knows the plot:
// it is drawn, and waiting its turn it was seen to change after the camera had jumped to it
// (a city without its buildings). Not so in the globe view, where every plot would be near.
//
bool CvMap::isLayoutAtOnce(const CvPlot* pPlot) const
{
	if (pPlot->isActiveVisible(true))
	{
		return isNearCamera(pPlot);
	}

	return (pPlot->isRevealed(GC.getGameINLINE().getActiveTeam(), true) && isInCameraRange(pPlot, false));
}


//
// Whether a plot is on the screen or near it: within LAYOUT_CAMERA_RANGE_X plots either side
// of the plot the camera looks at and LAYOUT_CAMERA_RANGE_Y plots above or below it. The DLL
// cannot ask how far the camera is zoomed out or how large the window is, so the range is a
// fixed one, wider than the view at the zoom a game starts with; the defines of the same
// names change it. With the camera zoomed far out, the plots at the edges of the screen are
// beyond it and wait for their turn. In the globe view every plot is near.
//
static const int LAYOUT_CAMERA_RANGE_X = 14;
static const int LAYOUT_CAMERA_RANGE_Y = 9;

bool CvMap::isNearCamera(const CvPlot* pPlot) const
{
	static int iInSight = -1;

	if (iInSight == -1)
	{
		iInSight = ((GC.getDefineINT("LAYOUTS_IN_SIGHT_AT_ONCE") != 0) ? 1 : 0);
	}

	return ((iInSight != 0) || isInCameraRange(pPlot, true));
}


void CvMap::getCameraRange(int& iRangeX, int& iRangeY) const
{
	static int iX = 0;
	static int iY = 0;

	if (iX == 0)
	{
		iY = ((GC.getDefineINT("LAYOUT_CAMERA_RANGE_Y") > 0) ? GC.getDefineINT("LAYOUT_CAMERA_RANGE_Y") : LAYOUT_CAMERA_RANGE_Y);
		iX = ((GC.getDefineINT("LAYOUT_CAMERA_RANGE_X") > 0) ? GC.getDefineINT("LAYOUT_CAMERA_RANGE_X") : LAYOUT_CAMERA_RANGE_X);
	}

	iRangeX = iX;
	iRangeY = iY;
}


// The same without the define; bGlobeView is the answer for the globe view. The camera is
// asked each time: an answer kept for a clock tick could be the one from before a jump.
bool CvMap::isInCameraRange(const CvPlot* pPlot, bool bGlobeView) const
{
	int iRangeX;
	int iRangeY;
	getCameraRange(iRangeX, iRangeY);

	const CvPlot* pLookAt = (gDLL->getEngineIFace()->isGlobeviewUp() ? NULL : gDLL->getInterfaceIFace()->getLookAtPlot());

	if (pLookAt == NULL)
	{
		return bGlobeView;
	}

	return ((xDistance(pPlot->getX_INLINE(), pLookAt->getX_INLINE()) <= iRangeX) &&
		(yDistance(pPlot->getY_INLINE(), pLookAt->getY_INLINE()) <= iRangeY));
}


#ifdef BRIDGED_PROFILE
// Counts a layout the exe has just been told to make, by where it is.
void CvMap::countLayoutMade(const CvPlot* pPlot, bool bCity) const
{
	static BridgedProfileSample aSamples[2][3] = {
		{
			{ "layout made, city: in sight and near the camera" },
			{ "layout made, city: in sight, off the screen" },
			{ "layout made, city: in the fog" },
		},
		{
			{ "layout made, plot: in sight and near the camera" },
			{ "layout made, plot: in sight, off the screen" },
			{ "layout made, plot: in the fog" },
		},
	};

	bridgedProfileAdd(&aSamples[bCity ? 0 : 1][pPlot->isActiveVisible(true) ? (isNearCamera(pPlot) ? 0 : 1) : 2], 0);
}
#endif


//
// How many plots each team takes to have a goody hut (CvPlot::isRevealedGoody()): counted
// over the map the first time it is asked for after the map is made or loaded, and kept by
// CvPlot::setRevealedImprovementType() from then on. CvUnitAI::AI_goody() looks at every
// plot within reach of the unit for one, long after the last hut is gone; with none known
// to the team it has nothing to look for.
//
bool CvMap::isAnyRevealedGoody(TeamTypes eTeam) const
{
	if (!m_bRevealedGoodyCounted)
	{
		// counted here: the main thread's to do (BridgedThreads.h)
		if (BridgedThreads::isInBurst())
		{
			return true;
		}

		for (int iTeam = 0; iTeam < MAX_TEAMS; iTeam++)
		{
			m_aiRevealedGoodyPlots[iTeam] = 0;
		}

		for (int iI = 0; iI < numPlotsINLINE(); iI++)
		{
			const CvPlot* pLoopPlot = plotByIndexINLINE(iI);

			for (int iTeam = 0; iTeam < MAX_TEAMS; iTeam++)
			{
				const ImprovementTypes eImprovement = pLoopPlot->getRevealedImprovementType((TeamTypes)iTeam, false);

				if ((eImprovement != NO_IMPROVEMENT) && GC.getImprovementInfo(eImprovement).isGoody())
				{
					m_aiRevealedGoodyPlots[iTeam]++;
				}
			}
		}

		m_bRevealedGoodyCounted = true;
	}

	return (m_aiRevealedGoodyPlots[eTeam] > 0);
}

void CvMap::changeRevealedGoodyPlots(TeamTypes eTeam, int iChange)
{
	if (m_bRevealedGoodyCounted)
	{
		m_aiRevealedGoodyPlots[eTeam] += iChange;
		FAssert(m_aiRevealedGoodyPlots[eTeam] >= 0);
	}
}


bool CvMap::isStockSymbolUpdates() const
{
	static int iStock = -1;

	if (iStock == -1)
	{
		iStock = ((GC.getDefineINT("STOCK_SYMBOL_UPDATES") != 0) ? 1 : 0);
	}

	return (iStock != 0);
}


// The symbol updates kept back while CvGame::update() ran: see CvPlot::updateSymbols().
// Also makes the symbols that were left out because the active team could not see the
// plot, once it can: see CvPlot::updateSymbols() and CvPlot::updateFeatureSymbol().
// Revealing a plot does that itself; looking again here, each time the exe is about to
// get the screen, covers every other way a plot can come to be seen.
//
// The yield and route symbols of a plot away from the camera (isNearCamera()) are not all
// made at once: making them is the exe's work, 0.1 to 0.4 ms a plot on a huge map, and after
// a round of AI turns late in a game some hundred plots wait, nearly all of them off the
// screen. Those take their turn, SYMBOL_PLOTS_PER_UPDATE (8 if not set) for each call, from
// the plot after the last one made. Those the camera comes near in the meantime are made
// before the frame that shows them: see updateSymbolsNearCamera(). Trees wait in a list of
// their own: see redrawWaiting().
//
// SYMBOLS_OFF_SCREEN_AT_ONCE: a global define that makes them all at once, as before;
// STOCK_SYMBOL_UPDATES does too.
//
void CvMap::updateDeferredSymbols()
{
	PROFILE_FUNC();

	if (!m_bSymbolsDirty && !m_bSymbolsStale)
	{
		return;
	}
	m_bSymbolsDirty = false;

	static int iAtOnce = -1;
	static int iPerUpdate = 8;
	if (iAtOnce == -1)
	{
		iAtOnce = (((GC.getDefineINT("SYMBOLS_OFF_SCREEN_AT_ONCE") != 0) || isStockSymbolUpdates()) ? 1 : 0);
		if (GC.getDefineINT("SYMBOL_PLOTS_PER_UPDATE") > 0)
		{
			iPerUpdate = GC.getDefineINT("SYMBOL_PLOTS_PER_UPDATE");
		}
	}

#ifdef BRIDGED_PROFILE
	static BridgedProfileSample aSamples[3] = { { "symbols made after the turns: plot near the camera" }, { "symbols made after the turns: plot off the screen, in its turn" },
		{ "symbols made after the turns: plots off the screen left waiting; calls = plots" } };
	int iWaiting = 0;
#endif

	const int iNumPlots = numPlotsINLINE();
	int iLeft = iPerUpdate;
	int iFirstWaiting = -1;
	bool bStale = false;

	if ((m_iSymbolsNext < 0) || (m_iSymbolsNext >= iNumPlots))
	{
		m_iSymbolsNext = 0;
	}

	for (int iCount = 0; iCount < iNumPlots; iCount++)
	{
		const int iI = ((m_iSymbolsNext + iCount) % iNumPlots);
		CvPlot* pLoopPlot = plotByIndexINLINE(iI);

		if ((iAtOnce == 0) && pLoopPlot->isDeferredSymbolsWaiting())
		{
			if (!isNearCamera(pLoopPlot))
			{
				if (iLeft <= 0)
				{
					if (iFirstWaiting == -1)
					{
						iFirstWaiting = iI;
					}
#ifdef BRIDGED_PROFILE
					iWaiting++;
#endif
					continue;
				}
				iLeft--;
#ifdef BRIDGED_PROFILE
				bridgedProfileAdd(&aSamples[1], 0);
#endif
			}
#ifdef BRIDGED_PROFILE
			else
			{
				bridgedProfileAdd(&aSamples[0], 0);
			}
#endif
		}

		if (pLoopPlot->updateDeferredSymbols())
		{
			bStale = true;
		}
	}

	m_bSymbolsStale = bStale;

	if (iFirstWaiting != -1)
	{
		// the next call goes on from the first plot left waiting
		m_bSymbolsDirty = true;
		m_iSymbolsNext = iFirstWaiting;
#ifdef BRIDGED_PROFILE
		bridgedProfileAdd(&aSamples[2], 0, iWaiting);
#endif
	}
}


// Called before each frame, by way of the exe's questions about layouts (see redrawWaiting()),
// while symbols are waiting: when the camera has moved to another plot, those around it are
// made. CvGame::update() runs only some four times a second, and after a click on the minimap
// the roads, and the trees that make room for them, were seen to change. In the globe view
// they are left to updateDeferredSymbols().
void CvMap::updateSymbolsNearCamera()
{
	const CvPlot* pLookAt = gDLL->getInterfaceIFace()->getLookAtPlot();

	if ((pLookAt == m_pSymbolsLookAt) || (pLookAt == NULL))
	{
		return;
	}
	m_pSymbolsLookAt = pLookAt;

	if (gDLL->getEngineIFace()->isGlobeviewUp())
	{
		return;
	}

	PROFILE_FUNC();

	int iRangeX;
	int iRangeY;
	getCameraRange(iRangeX, iRangeY);

	for (int iDX = -iRangeX; iDX <= iRangeX; iDX++)
	{
		for (int iDY = -iRangeY; iDY <= iRangeY; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pLookAt->getX_INLINE(), pLookAt->getY_INLINE(), iDX, iDY);

			if ((pLoopPlot != NULL) && pLoopPlot->isDeferredSymbolsWaiting() && pLoopPlot->updateDeferredSymbols())
			{
				m_bSymbolsStale = true;
			}
		}
	}
}


//
// Redraws of terrain and of trees put off until the exe has the screen.
//
// Global warming turns a few plots a turn to desert late in a game with nuclear weapons, and
// the exe takes 10 ms on a huge map to redraw the ground of each (RebuildPlot). Forests and
// jungles are cut down and grow, and the exe takes 0.6 ms a plot for the trees
// (RebuildTileArt) and, at the end of a game turn in which any changed, some 6 ms more to
// bring the minimap up to date. While CvGame::update() runs, such a plot is only put on one
// of two lists.
//
// What must not be seen is a plot that changes its look after the camera has come to it. A
// click on the minimap moves the camera there in a single frame, and CvGame::update() is
// called only some four times a second during a human's turn, so looking at the lists there
// is not enough. The exe asks every plot with a layout about it before each frame
// (CvPlot::isLayoutDirty()), when the camera is already where the frame will show it, and
// that is where redrawWaiting(true) is called from.
//
// (All of this was looked at frame by frame: docs/optimizations/redraws-off-screen.md.)
//
// Trees redrawn at that point are right in the same frame. So they wait until the camera is
// within REDRAW_CAMERA_RANGE plots, which is wider than the view at any zoom short of the
// globe view, or until the first of them has waited TREE_REDRAW_TURNS game turns, for the
// sake of the minimap.
//
// The ground redrawn at that point is right only in the frame after. So it does not wait for
// the camera: what is near it or in sight of the active team is redrawn before
// CvGame::update() returns, and the rest before the next frames, a plot or more for each,
// which is over some tenths of a second after the turn has begun.
//
// REDRAWS_AT_ONCE: a global define that has everything redrawn when it changes, as before;
// STOCK_SYMBOL_UPDATES does too.
//
static const int REDRAW_CAMERA_RANGE = 25;
static const int TREE_REDRAW_TURNS = 10;
static const double TERRAIN_REDRAW_MS_PER_FRAME = 8.0;
static const double TREE_REDRAW_MS_PER_FRAME = 3.0;

bool CvMap::isRedrawsHeld() const
{
	static int iAtOnce = -1;

	if (iAtOnce == -1)
	{
		iAtOnce = ((GC.getDefineINT("REDRAWS_AT_ONCE") != 0) ? 1 : 0);
	}

	return ((iAtOnce == 0) && m_bSymbolsDeferred);
}

void CvMap::holdTerrainRedraw(CvPlot* pPlot)
{
	if (std::find(m_apTerrainRedraws.begin(), m_apTerrainRedraws.end(), pPlot) == m_apTerrainRedraws.end())
	{
		m_apTerrainRedraws.push_back(pPlot);
	}
	m_bRedrawsWaiting = true;
}

void CvMap::holdTreeRedraw(CvPlot* pPlot)
{
	if (m_apTreeRedraws.empty())
	{
		m_iTreeRedrawsTurn = GC.getGameINLINE().getGameTurn();
		m_bTreeRedrawsDue = false;
	}
	if (!pPlot->isTreeRedrawWaiting())
	{
		pPlot->setTreeRedrawWaiting(true);
		m_apTreeRedraws.push_back(pPlot);
	}
	m_bRedrawsWaiting = true;
}

static double redrawMsSince(const LARGE_INTEGER& kStart)
{
	LARGE_INTEGER kFrequency;
	LARGE_INTEGER kNow;
	QueryPerformanceFrequency(&kFrequency);
	QueryPerformanceCounter(&kNow);
	return ((double)(kNow.QuadPart - kStart.QuadPart) * 1000.0 / (double)kFrequency.QuadPart);
}

// bFrame: the exe is about to draw a frame (it asks many plots for each, and only the first
// question finds something to do). Otherwise CvGame::update() is about to return.
void CvMap::redrawWaiting(bool bFrame)
{
	if (!m_bRedrawsWaiting)
	{
		return;
	}

	// in the globe view every plot is near
	const CvPlot* pLookAt = (gDLL->getEngineIFace()->isGlobeviewUp() ? NULL : gDLL->getInterfaceIFace()->getLookAtPlot());
	const DWORD uiNow = GetTickCount();
	const bool bMoved = (!bFrame || (pLookAt != m_pRedrawLookAt));

	if (!bMoved && (uiNow == m_uiRedrawTime))
	{
		return;
	}
	m_pRedrawLookAt = pLookAt;
	m_uiRedrawTime = uiNow;
	m_bRedrawsWaiting = false;		// nothing below comes back here

	PROFILE_FUNC();

	const bool bAll = ((pLookAt == NULL) || gDLL->GetWorldBuilderMode());

	if (!m_apTreeRedraws.empty() && ((GC.getGameINLINE().getGameTurn() - m_iTreeRedrawsTurn) >= TREE_REDRAW_TURNS))
	{
		m_bTreeRedrawsDue = true;
	}

	for (int iList = 0; iList < 2; iList++)
	{
		const bool bTrees = (iList == 1);
		std::vector<CvPlot*>& apWaiting = (bTrees ? m_apTreeRedraws : m_apTerrainRedraws);
		const double fMost = (bTrees ? TREE_REDRAW_MS_PER_FRAME : TERRAIN_REDRAW_MS_PER_FRAME);
		bool bInTurn = (bFrame && (!bTrees || m_bTreeRedrawsDue));
		LARGE_INTEGER kStart;
		size_t iKept = 0;

		QueryPerformanceCounter(&kStart);

		for (size_t iI = 0; iI < apWaiting.size(); iI++)
		{
			CvPlot* pPlot = apWaiting[iI];

			if (bTrees && !pPlot->isTreeRedrawWaiting())
			{
				continue;		// made in the meantime: see CvPlot::updateFeatureSymbol()
			}

			const bool bNear = (bAll || (stepDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pLookAt->getX_INLINE(), pLookAt->getY_INLINE()) <= REDRAW_CAMERA_RANGE) ||
				(!bTrees && pPlot->isActiveVisible(false)));

			if (!bNear)
			{
				if (!bInTurn)
				{
					apWaiting[iKept++] = pPlot;
					continue;
				}
			}
#ifdef BRIDGED_PROFILE
			static BridgedProfileSample aSamples[2][3] = {
				{ { "redraw, terrain: near or in sight, as update returns" }, { "redraw, terrain: in its turn, before a frame" }, { "redraw, terrain: THE CAMERA CAME TO IT" } },
				{ { "redraw, trees: near, as update returns" }, { "redraw, trees: in its turn, before a frame" }, { "redraw, trees: the camera came to it" } } };
			BridgedProfileManual kTimer(&aSamples[iList][!bNear ? 1 : (bFrame ? 2 : 0)]);
#endif
			if (bTrees)
			{
				pPlot->updateFeatureSymbol();
			}
			else
			{
				gDLL->getEngineIFace()->RebuildPlot(pPlot->getX_INLINE(), pPlot->getY_INLINE(), false, true);
			}

			if (!bNear && (redrawMsSince(kStart) >= fMost))
			{
				bInTurn = false;
			}
		}

		apWaiting.resize(iKept);
	}

	if (m_apTreeRedraws.empty())
	{
		m_bTreeRedrawsDue = false;
	}
	m_bRedrawsWaiting = (!m_apTerrainRedraws.empty() || !m_apTreeRedraws.empty());
}


void CvMap::updateMinimapColor()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateMinimapColor();
	}
}


void CvMap::updateSight(bool bIncrement)
{
	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateSight(bIncrement, false);
	}

	GC.getGameINLINE().updatePlotGroups();
}


void CvMap::updateIrrigated()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateIrrigated();
	}
}


void CvMap::updateCenterUnit()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateCenterUnit();
	}
}


void CvMap::updateWorkingCity()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateWorkingCity();
	}
}


void CvMap::updateMinOriginalStartDist(CvArea* pArea)
{
	PROFILE_FUNC();

	CvPlot* pStartingPlot;
	CvPlot* pLoopPlot;
	int iDist;
	int iI, iJ;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		pLoopPlot = plotByIndexINLINE(iI);

		if (pLoopPlot->area() == pArea)
		{
			pLoopPlot->setMinOriginalStartDist(-1);
		}
	}

	for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		pStartingPlot = GET_PLAYER((PlayerTypes)iI).getStartingPlot();

		if (pStartingPlot != NULL)
		{
			if (pStartingPlot->area() == pArea)
			{
				for (iJ = 0; iJ < numPlotsINLINE(); iJ++)
				{
					pLoopPlot = plotByIndexINLINE(iJ);

					if (pLoopPlot->area() == pArea)
					{
						
						//iDist = GC.getMapINLINE().calculatePathDistance(pStartingPlot, pLoopPlot);
						iDist = stepDistance(pStartingPlot->getX_INLINE(), pStartingPlot->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());

						if (iDist != -1)
						{
						    //int iCrowDistance = plotDistance(pStartingPlot->getX_INLINE(), pStartingPlot->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
						    //iDist = std::min(iDist,  iCrowDistance * 2);
							if ((pLoopPlot->getMinOriginalStartDist() == -1) || (iDist < pLoopPlot->getMinOriginalStartDist()))
							{
								pLoopPlot->setMinOriginalStartDist(iDist);
							}
						}
					}
				}
			}
		}
	}
}


void CvMap::updateYield()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateYield();
	}
}


void CvMap::verifyUnitValidPlot()
{
	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->verifyUnitValidPlot();
	}
}


// pPlot1 of pPlotGroup1 and pPlot2 of pPlotGroup2 are the two plots the groups are joined by,
// if the caller has them.
void CvMap::combinePlotGroups(PlayerTypes ePlayer, CvPlotGroup* pPlotGroup1, CvPlotGroup* pPlotGroup2, const CvPlot* pPlot1, const CvPlot* pPlot2)
{
	CLLNode<XYCoords>* pPlotNode;
	CvPlotGroup* pNewPlotGroup;
	CvPlotGroup* pOldPlotGroup;
	CvPlot* pPlot;

	FAssertMsg(pPlotGroup1 != NULL, "pPlotGroup is not assigned to a valid value");
	FAssertMsg(pPlotGroup2 != NULL, "pPlotGroup is not assigned to a valid value");

	if (pPlotGroup1 == pPlotGroup2)
	{
		return;
	}

	// The joined group is known to be connected if both were, each plot reaching every other,
	// and the step between the two plots leads both ways: see CvPlotGroup::isKnownConnected().
	const TeamTypes eTeam = GET_PLAYER(ePlayer).getTeam();
	const bool bMergeKnown = ((pPlot1 != NULL) && (pPlot2 != NULL) && pPlot1->isTradeNetwork(eTeam) && pPlot2->isTradeNetwork(eTeam) &&
		pPlot1->isTradeNetworkConnected(pPlot2, eTeam) && pPlot2->isTradeNetworkConnected(pPlot1, eTeam) &&
		pPlotGroup1->isMergeKnown() && pPlotGroup2->isMergeKnown());
#ifdef BRIDGED_PROFILE
	static BridgedProfileSample aMergeSamples[2] = { { "plot group joined: stays known; calls = plots" }, { "plot group joined: no longer known; calls = plots" } };
	bridgedProfileAdd(&aMergeSamples[bMergeKnown ? 0 : 1], 0, pPlotGroup1->getLengthPlots() + pPlotGroup2->getLengthPlots());
#endif

	if (pPlotGroup1->getLengthPlots() > pPlotGroup2->getLengthPlots())
	{
		pNewPlotGroup = pPlotGroup1;
		pOldPlotGroup = pPlotGroup2;
	}
	else
	{
		pNewPlotGroup = pPlotGroup2;
		pOldPlotGroup = pPlotGroup1;
	}

	pPlotNode = pOldPlotGroup->headPlotsNode();
	while (pPlotNode != NULL)
	{
		pPlot = plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);
		pNewPlotGroup->addPlot(pPlot);
		pPlotNode = pOldPlotGroup->deletePlotsNode(pPlotNode);
	}

	if (bMergeKnown)
	{
		pNewPlotGroup->setMergeKnown();
	}
	else
	{
		// joined by a step that may lead only one way: see CvPlotGroup::isKnownConnected()
		pNewPlotGroup->forgetConnected();
	}
}

CvPlot* CvMap::syncRandPlot(int iFlags, int iArea, int iMinUnitDistance, int iTimeout)
{
	CvPlot* pPlot;
	CvPlot* pTestPlot;
	CvPlot* pLoopPlot;
	bool bValid;
	int iCount;
	int iDX, iDY;

	pPlot = NULL;

	iCount = 0;

	while (iCount < iTimeout)
	{
		pTestPlot = plotSorenINLINE(GC.getGameINLINE().getSorenRandNum(getGridWidthINLINE(), "Rand Plot Width"), GC.getGameINLINE().getSorenRandNum(getGridHeightINLINE(), "Rand Plot Height"));

		FAssertMsg(pTestPlot != NULL, "TestPlot is not assigned a valid value");

		if ((iArea == -1) || (pTestPlot->getArea() == iArea))
		{
			bValid = true;

			if (bValid)
			{
				if (iMinUnitDistance != -1)
				{
					for (iDX = -(iMinUnitDistance); iDX <= iMinUnitDistance; iDX++)
					{
						for (iDY = -(iMinUnitDistance); iDY <= iMinUnitDistance; iDY++)
						{
							pLoopPlot	= plotXY(pTestPlot->getX_INLINE(), pTestPlot->getY_INLINE(), iDX, iDY);

							if (pLoopPlot != NULL)
							{
								if (pLoopPlot->isUnit())
								{
									bValid = false;
								}
							}
						}
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_LAND)
				{
					if (pTestPlot->isWater())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_UNOWNED)
				{
					if (pTestPlot->isOwned())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_ADJACENT_UNOWNED)
				{
					if (pTestPlot->isAdjacentOwned())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_ADJACENT_LAND)
				{
					if (!(pTestPlot->isAdjacentToLand()))
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_PASSIBLE)
				{
					if (pTestPlot->isImpassable())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_NOT_VISIBLE_TO_CIV)
				{
					if (pTestPlot->isVisibleToCivTeam())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_NOT_CITY)
				{
					if (pTestPlot->isCity())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				pPlot = pTestPlot;
				break;
			}
		}

		iCount++;
	}

	return pPlot;
}


CvCity* CvMap::findCity(int iX, int iY, PlayerTypes eOwner, TeamTypes eTeam, bool bSameArea, bool bCoastalOnly, TeamTypes eTeamAtWarWith, DirectionTypes eDirection, CvCity* pSkipCity)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvCity* pBestCity;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	// XXX look for barbarian cities???

	iBestValue = MAX_INT;
	pBestCity = NULL;

	for (iI = nextPlayerSlotInUse(-1, MAX_PLAYERS); iI < MAX_PLAYERS; iI = nextPlayerSlotInUse(iI, MAX_PLAYERS))
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if ((eOwner == NO_PLAYER) || (iI == eOwner))
			{
				if ((eTeam == NO_TEAM) || (GET_PLAYER((PlayerTypes)iI).getTeam() == eTeam))
				{
					for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
					{
						if (!bSameArea || (pLoopCity->area() == plotINLINE(iX, iY)->area()) || (bCoastalOnly && (pLoopCity->waterArea() == plotINLINE(iX, iY)->area())))
						{
							if (!bCoastalOnly || pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
							{
								if ((eTeamAtWarWith == NO_TEAM) || atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), eTeamAtWarWith))
								{
									if ((eDirection == NO_DIRECTION) || (estimateDirection(dxWrap(pLoopCity->getX_INLINE() - iX), dyWrap(pLoopCity->getY_INLINE() - iY)) == eDirection))
									{
										if ((pSkipCity == NULL) || (pLoopCity != pSkipCity))
										{
											iValue = plotDistance(iX, iY, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());

											if (iValue < iBestValue)
											{
												iBestValue = iValue;
												pBestCity = pLoopCity;
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	return pBestCity;
}


CvSelectionGroup* CvMap::findSelectionGroup(int iX, int iY, PlayerTypes eOwner, bool bReadyToSelect, bool bWorkers)
{
	CvSelectionGroup* pLoopSelectionGroup;
	CvSelectionGroup* pBestSelectionGroup;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	// XXX look for barbarian cities???

	iBestValue = MAX_INT;
	pBestSelectionGroup = NULL;

	for (iI = nextPlayerSlotInUse(-1, MAX_PLAYERS); iI < MAX_PLAYERS; iI = nextPlayerSlotInUse(iI, MAX_PLAYERS))
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if ((eOwner == NO_PLAYER) || (iI == eOwner))
			{
				for(pLoopSelectionGroup = GET_PLAYER((PlayerTypes)iI).firstSelectionGroup(&iLoop); pLoopSelectionGroup != NULL; pLoopSelectionGroup = GET_PLAYER((PlayerTypes)iI).nextSelectionGroup(&iLoop))
				{
					if (!bReadyToSelect || pLoopSelectionGroup->readyToSelect())
					{
						if (!bWorkers || pLoopSelectionGroup->hasWorker())
						{
							iValue = plotDistance(iX, iY, pLoopSelectionGroup->getX(), pLoopSelectionGroup->getY());

							if (iValue < iBestValue)
							{
								iBestValue = iValue;
								pBestSelectionGroup = pLoopSelectionGroup;
							}
						}
					}
				}
			}
		}
	}

	return pBestSelectionGroup;
}


CvArea* CvMap::findBiggestArea(bool bWater)
{
	CvArea* pLoopArea;
	CvArea* pBestArea;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestArea = NULL;

	for(pLoopArea = firstArea(&iLoop); pLoopArea != NULL; pLoopArea = nextArea(&iLoop))
	{
		if (pLoopArea->isWater() == bWater)
		{
			iValue = pLoopArea->getNumTiles();

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestArea = pLoopArea;
			}
		}
	}

	return pBestArea;
}


int CvMap::getMapFractalFlags()
{
	int wrapX = 0;
	if (isWrapXINLINE())
	{
		wrapX = (int)CvFractal::FRAC_WRAP_X;
	}

	int wrapY = 0;
	if (isWrapYINLINE())
	{
		wrapY = (int)CvFractal::FRAC_WRAP_Y;
	}

	return (wrapX | wrapY);
}


//"Check plots for wetlands or seaWater.  Returns true if found"
bool CvMap::findWater(CvPlot* pPlot, int iRange, bool bFreshWater)
{
	PROFILE("CvMap::findWater()");

	CvPlot* pLoopPlot;
	int iDX, iDY;

	for (iDX = -(iRange); iDX <= iRange; iDX++)
	{
		for (iDY = -(iRange); iDY <= iRange; iDY++)
		{
			pLoopPlot	= plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (bFreshWater)
				{
					if (pLoopPlot->isFreshWater())
					{
						return true;
					}
				}
				else
				{
					if (pLoopPlot->isWater())
					{
						return true;
					}
				}
			}
		}
	}

	return false;
}


bool CvMap::isPlot(int iX, int iY) const
{
	return isPlotINLINE(iX, iY);
}


int CvMap::numPlots() const																											 
{
	return numPlotsINLINE();
}


int CvMap::plotNum(int iX, int iY) const
{
	return plotNumINLINE(iX, iY);
}


int CvMap::plotX(int iIndex) const
{
	return (iIndex % getGridWidthINLINE());
}


int CvMap::plotY(int iIndex) const
{
	return (iIndex / getGridWidthINLINE());
}


int CvMap::pointXToPlotX(float fX)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return (int)(((fX + (fWidth/2.0f)) / fWidth) * getGridWidthINLINE());
}


float CvMap::plotXToPointX(int iX)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return ((iX * fWidth) / ((float)getGridWidthINLINE())) - (fWidth / 2.0f) + (GC.getPLOT_SIZE() / 2.0f);
}


int CvMap::pointYToPlotY(float fY)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return (int)(((fY + (fHeight/2.0f)) / fHeight) * getGridHeightINLINE());
}


float CvMap::plotYToPointY(int iY)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return ((iY * fHeight) / ((float)getGridHeightINLINE())) - (fHeight / 2.0f) + (GC.getPLOT_SIZE() / 2.0f);
}


float CvMap::getWidthCoords()																	
{
	return (GC.getPLOT_SIZE() * ((float)getGridWidthINLINE()));
}


float CvMap::getHeightCoords()																	
{
	return (GC.getPLOT_SIZE() * ((float)getGridHeightINLINE()));
}


int CvMap::maxPlotDistance()
{
	return std::max(1, plotDistance(0, 0, ((isWrapXINLINE()) ? (getGridWidthINLINE() / 2) : (getGridWidthINLINE() - 1)), ((isWrapYINLINE()) ? (getGridHeightINLINE() / 2) : (getGridHeightINLINE() - 1))));
}


int CvMap::maxStepDistance()
{
	return std::max(1, stepDistance(0, 0, ((isWrapXINLINE()) ? (getGridWidthINLINE() / 2) : (getGridWidthINLINE() - 1)), ((isWrapYINLINE()) ? (getGridHeightINLINE() / 2) : (getGridHeightINLINE() - 1))));
}


int CvMap::getGridWidth() const
{
	return getGridWidthINLINE();
}


int CvMap::getGridHeight() const
{
	return getGridHeightINLINE();
}


int CvMap::getLandPlots()
{
	return m_iLandPlots;
}


void CvMap::changeLandPlots(int iChange)
{
	m_iLandPlots = (m_iLandPlots + iChange);
	FAssert(getLandPlots() >= 0);
}


int CvMap::getOwnedPlots()
{
	return m_iOwnedPlots;
}


void CvMap::changeOwnedPlots(int iChange)
{
	m_iOwnedPlots = (m_iOwnedPlots + iChange);
	FAssert(getOwnedPlots() >= 0);
}


int CvMap::getTopLatitude()
{
	return m_iTopLatitude;
}


int CvMap::getBottomLatitude()
{
	return m_iBottomLatitude;
}


int CvMap::getNextRiverID()
{
	return m_iNextRiverID;
}


void CvMap::incrementNextRiverID()
{
	m_iNextRiverID++;
}


bool CvMap::isWrapX()
{
	return isWrapXINLINE();
}


bool CvMap::isWrapY()
{
	return isWrapYINLINE();
}

bool CvMap::isWrap()
{
	return isWrapINLINE();
}

WorldSizeTypes CvMap::getWorldSize()
{
	return GC.getInitCore().getWorldSize();
}


ClimateTypes CvMap::getClimate()
{
	return GC.getInitCore().getClimate();
}


SeaLevelTypes CvMap::getSeaLevel()
{
	return GC.getInitCore().getSeaLevel();
}



int CvMap::getNumCustomMapOptions()
{
	return GC.getInitCore().getNumCustomMapOptions();
}


CustomMapOptionTypes CvMap::getCustomMapOption(int iOption)
{
	return GC.getInitCore().getCustomMapOption(iOption);
}


int CvMap::getNumBonuses(BonusTypes eIndex)													
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiNumBonus[eIndex];
}


void CvMap::changeNumBonuses(BonusTypes eIndex, int iChange)									
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	m_paiNumBonus[eIndex] = (m_paiNumBonus[eIndex] + iChange);
	FAssert(getNumBonuses(eIndex) >= 0);
}


int CvMap::getNumBonusesOnLand(BonusTypes eIndex)													
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiNumBonusOnLand[eIndex];
}


void CvMap::changeNumBonusesOnLand(BonusTypes eIndex, int iChange)									
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	m_paiNumBonusOnLand[eIndex] = (m_paiNumBonusOnLand[eIndex] + iChange);
	FAssert(getNumBonusesOnLand(eIndex) >= 0);
}


CvPlot* CvMap::plotByIndex(int iIndex) const
{
	return plotByIndexINLINE(iIndex);
}


CvPlot* CvMap::plot(int iX, int iY) const
{
	return plotINLINE(iX, iY);
}


CvPlot* CvMap::pointToPlot(float fX, float fY)													
{
	return plotINLINE(pointXToPlotX(fX), pointYToPlotY(fY));
}


int CvMap::getIndexAfterLastArea()																
{
	return m_areas.getIndexAfterLast();
}


int CvMap::getNumAreas()																		
{
	return m_areas.getCount();
}


int CvMap::getNumLandAreas()
{
	CvArea* pLoopArea;
	int iNumLandAreas;
	int iLoop;

	iNumLandAreas = 0;

	for(pLoopArea = GC.getMap().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMap().nextArea(&iLoop))
	{
		if (!(pLoopArea->isWater()))
		{
			iNumLandAreas++;
		}
	}

	return iNumLandAreas;
}


CvArea* CvMap::getArea(int iID)																
{
	return m_areas.getAt(iID);
}


CvArea* CvMap::addArea()
{
	return m_areas.add();
}


void CvMap::deleteArea(int iID)
{
	m_areas.removeAt(iID);
}


CvArea* CvMap::firstArea(int *pIterIdx, bool bRev)
{
	return !bRev ? m_areas.beginIter(pIterIdx) : m_areas.endIter(pIterIdx);
}


CvArea* CvMap::nextArea(int *pIterIdx, bool bRev)
{
	return !bRev ? m_areas.nextIter(pIterIdx) : m_areas.prevIter(pIterIdx);
}


void CvMap::recalculateAreas()
{
	PROFILE("CvMap::recalculateAreas");

	setFoundValuesAllDirty();	// city-site scores read which area a plot is in

	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->setArea(FFreeList::INVALID_INDEX);
	}

	m_areas.removeAll();

	calculateAreas();
	m_bSeasDirty = true;
}


const std::vector<int>& CvMap::getAreaPlotIndices(int iArea) const
{
	if (m_bAreaPlotsDirty)
	{
		PROFILE("CvMap::getAreaPlotIndices: lists made");

		m_aaiAreaPlots.clear();

		for (int iI = 0; iI < numPlotsINLINE(); iI++)
		{
			m_aaiAreaPlots[m_pMapPlots[iI].getArea()].push_back(iI);
		}

		m_bAreaPlotsDirty = false;
	}

	static const std::vector<int> aiNone;
	std::map<int, std::vector<int> >::const_iterator it = m_aaiAreaPlots.find(iArea);
	return ((it != m_aaiAreaPlots.end()) ? it->second : aiNone);
}


//
// The plots with a bonus.
//
// CvPlayer::countOwnedBonuses() and countUnimprovedBonuses() count plots by tests that a plot
// with no bonus cannot pass, whoever asks: a team sees no bonus where there is none. They go
// through these lists instead of the whole map and test each plot as before. The lists hold
// what is on the plot, not what a team can see of it.
//
void CvMap::rebuildBonusPlots() const
{
	PROFILE("CvMap::getBonusPlotIndices: lists made");

	m_aiBonusPlots.clear();
	m_aaiBonusPlots.resize(GC.getNumBonusInfos());

	for (size_t i = 0; i < m_aaiBonusPlots.size(); i++)
	{
		m_aaiBonusPlots[i].clear();
	}

	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		const BonusTypes eBonus = m_pMapPlots[iI].getBonusType();

		if (eBonus != NO_BONUS)
		{
			m_aiBonusPlots.push_back(iI);

			if ((eBonus >= 0) && (eBonus < (int)m_aaiBonusPlots.size()))
			{
				m_aaiBonusPlots[eBonus].push_back(iI);
			}
		}
	}

	m_bBonusPlotsDirty = false;
}


const std::vector<int>& CvMap::getBonusPlotIndices() const
{
	if (m_bBonusPlotsDirty)
	{
		rebuildBonusPlots();
	}
#ifdef BRIDGED_PROFILE
	else if (isMapCountsVerify())
	{
		// the lists as kept against the lists made now
		static BridgedProfileSample kWrong = { "bonus plots verify: LISTS DIFFER FROM THE MAP" };
		const std::vector<int> aiKept(m_aiBonusPlots);
		const std::vector<std::vector<int> > aaiKept(m_aaiBonusPlots);
		rebuildBonusPlots();
		if ((aiKept != m_aiBonusPlots) || (aaiKept != m_aaiBonusPlots))
		{
			bridgedProfileAdd(&kWrong, 0);
		}
	}
#endif

	return m_aiBonusPlots;
}


const std::vector<int>& CvMap::getBonusPlotIndices(BonusTypes eBonus) const
{
	getBonusPlotIndices();	// makes the lists if need be

	static const std::vector<int> aiNone;
	return (((eBonus >= 0) && (eBonus < (int)m_aaiBonusPlots.size())) ? m_aaiBonusPlots[eBonus] : aiNone);
}


bool CvMap::isMapCountsVerify() const
{
#ifdef BRIDGED_PROFILE
	static int iVerify = -1;
	if (iVerify == -1)
	{
		iVerify = (GC.getDefineINT("MAP_COUNTS_VERIFY") != 0) ? 1 : 0;
	}
	return (iVerify != 0);
#else
	return false;
#endif
}


// See CvMap.h.
const int* CvMap::getCoastWaterTiles() const
{
	static int iStock = -1;
	if (iStock == -1)
	{
		iStock = (GC.getDefineINT("COASTAL_LAND_STOCK") != 0) ? 1 : 0;
	}
	if (iStock != 0)
	{
		return NULL;
	}

	if (m_bCoastDirty)
	{
		if (BridgedThreads::isInBurst())
		{
			return NULL;
		}

		PROFILE("CvMap::getCoastWaterTiles: made");

		m_aiCoastWaterTiles.assign(numPlotsINLINE(), ((int)COAST_NO_WATER));

		for (int iI = 0; iI < numPlotsINLINE(); iI++)
		{
			const CvPlot& kPlot = m_pMapPlots[iI];
			for (int iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
			{
				const CvPlot* pAdjacentPlot = plotDirection(kPlot.getX_INLINE(), kPlot.getY_INLINE(), ((DirectionTypes)iJ));
				if ((pAdjacentPlot != NULL) && pAdjacentPlot->isWater())
				{
					if (pAdjacentPlot->area() == NULL)
					{
						return NULL;	// the areas are being made: not now
					}
					m_aiCoastWaterTiles[iI] = std::max(m_aiCoastWaterTiles[iI], pAdjacentPlot->area()->getNumTiles());
				}
			}
		}

		m_bCoastDirty = false;
	}

	return (m_aiCoastWaterTiles.empty() ? NULL : &m_aiCoastWaterTiles[0]);
}


//
// Step distances kept between requests.
//
// calculatePathDistance() asks the exe's step finder for the steps from one plot to another
// through plots that can be entered and are in one area (stepValid, stepDestValid in
// CvGameCoreUtils.cpp). The same requests are made again and again:
// CvCityAI::AI_cachePlayerCloseness asks for every city in range of every city, several
// times a turn.
//
// The answer is not simply the fewest steps. The exe's step finder keeps its search while
// the start stays the same (every request passes bReuse) and answers from what that search
// has already reached, so a distance depends on the requests made from that start before
// it: on the standard seeded game a quarter of the answers are more than the fewest steps,
// and one pair of plots in forty gets another answer than the time before. What an answer
// does follow from is the run of requests made since the start last changed, and where each
// plot's area is and whether it is impassable.
//
// So the runs are kept, a few for each start: the destinations asked for, in order, and the
// answers. A run of requests that goes the way of a kept run is answered from it without
// the exe. When it leaves the kept run, or there is none, the exe's step finder is reset and
// given the requests of the run so far, which leaves it holding what the stock game's would,
// and it answers from there on; what it answers is kept as a new run or added to the one
// followed. Kept runs are dropped when a plot changes area or changes between passable and
// impassable (stepDistancesChanged(), from CvPlot).
//
// CvUnitAI::AI_solveBlockageProblem() reads the path the step finder found, not only its
// length, so generateStepPath() brings the step finder up to the stock game's in the same
// way before the search, and the rest of that run is asked of the exe.
//
// STEP_DISTANCE_VERIFY, a global define for profile builds: the exe is asked every time, as
// in the stock game, each answer a kept run would have given is compared with the exe's,
// and each path read is compared with the path a reset step finder finds after the run's
// requests. The counts are in the profile.
//
#ifdef BRIDGED_PROFILE
static bool isStepDistanceVerify()
{
	static int iVerify = -1;
	if (iVerify == -1)
	{
		iVerify = (GC.getDefineINT("STEP_DISTANCE_VERIFY") != 0) ? 1 : 0;
	}
	return (iVerify != 0);
}

// The plots of the path the step finder last found, destination first.
static void stepFinderPath(const CvMap& kMap, std::vector<int>& aiPlots)
{
	aiPlots.clear();
	for (FAStarNode* pNode = gDLL->getFAStarIFace()->GetLastNode(&GC.getStepFinder()); pNode != NULL; pNode = pNode->m_pParent)
	{
		aiPlots.push_back(kMap.plotNumINLINE(pNode->m_iX, pNode->m_iY));
	}
}
#endif


void CvMap::resetPathDistance()
{
	SHADOW_EXE();	// see CvShadow.h
	gDLL->getFAStarIFace()->ForceReset(&GC.getStepFinder());

	// the stock game's step finder is as empty as this one now
	m_iStepStockStart = -1;
	m_aiStepStockDests.clear();
	m_aiStepStockDistances.clear();
	m_paStepRuns = NULL;
	m_iStepRunFollowed = -1;
	m_bStepRunLive = false;
	m_bStepRunUnkept = false;
	m_bStepExeAsStock = true;
}


// A request from iSource is about to be answered. The stock game's step finder starts a new
// search when the start is another plot: a new run.
void CvMap::noteStepStart(int iSource)
{
	if (m_uiStepRunsGeneration != m_uiStepGeneration)
	{
		// plots have changed: the kept runs are of another map
		m_aaStepRuns.clear();
		m_uiStepRunsGeneration = m_uiStepGeneration;
		m_paStepRuns = NULL;

		if ((iSource == m_iStepStockStart) && !m_bStepRunUnkept)
		{
			// The run under way goes on over the changed plots, as the stock step finder's
			// search does: the exe's from here, and nothing of it kept.
			matchStockStepFinder(iSource);
			endStepRunKeeping();
		}
	}

	if (iSource != m_iStepStockStart)
	{
		m_iStepStockStart = iSource;
		m_aiStepStockDests.clear();
		m_aiStepStockDistances.clear();
		m_iStepRunFollowed = -1;
		m_bStepRunLive = false;
		m_bStepRunUnkept = false;

		if (((int)m_aaStepRuns.size()) >= STEP_STARTS_MAX)
		{
			m_aaStepRuns.clear();
		}
		m_paStepRuns = &m_aaStepRuns[iSource];
	}
}


// Brings the exe's step finder to what the stock game's holds in the run under way from
// iSource, if it has missed a search.
void CvMap::matchStockStepFinder(int iSource)
{
	if (m_bStepExeAsStock)
	{
		return;
	}

#ifdef BRIDGED_PROFILE
	static BridgedProfileSample kSample = { "step finder: reset and given the run's requests" };
	BridgedProfileManual kTime(&kSample);
#endif

	FAssert(iSource == m_iStepStockStart);
	FAssert(!m_bStepRunUnkept);

	gDLL->getFAStarIFace()->ForceReset(&GC.getStepFinder());

	CvPlot* pStart = plotByIndexINLINE(iSource);
	for (size_t i = 0; i < m_aiStepStockDests.size(); i++)
	{
		CvPlot* pDest = plotByIndexINLINE(m_aiStepStockDests[i]);
		gDLL->getFAStarIFace()->GeneratePath(&GC.getStepFinder(), pStart->getX_INLINE(), pStart->getY_INLINE(), pDest->getX_INLINE(), pDest->getY_INLINE(), false, 0, true);
	}

	m_bStepExeAsStock = true;
}


// The rest of the run under way is asked of the exe, which holds what the stock game's step
// finder does, and none of it is kept.
void CvMap::endStepRunKeeping()
{
	FAssert(m_bStepExeAsStock);
	m_aiStepStockDests.clear();
	m_aiStepStockDistances.clear();
	m_iStepRunFollowed = -1;
	m_bStepRunLive = true;
	m_bStepRunUnkept = true;
}


// The kept run that goes the way the run under way has gone and has iDest next, or -1.
int CvMap::findStepRun(int iDest) const
{
	const std::vector<StepRun>& aRuns = *m_paStepRuns;
	const size_t uiAt = m_aiStepStockDests.size();

	if (m_iStepRunFollowed != -1)
	{
		const StepRun& kRun = aRuns[m_iStepRunFollowed];
		if ((kRun.aiDests.size() > uiAt) && (kRun.aiDests[uiAt] == iDest))
		{
			return m_iStepRunFollowed;
		}
	}

	for (int iI = 0; iI < (int)aRuns.size(); iI++)
	{
		const StepRun& kRun = aRuns[iI];
		if ((iI != m_iStepRunFollowed) && (kRun.aiDests.size() > uiAt) && (kRun.aiDests[uiAt] == iDest) &&
			std::equal(m_aiStepStockDests.begin(), m_aiStepStockDests.end(), kRun.aiDests.begin()))
		{
			return iI;
		}
	}

	return -1;
}


// The stock calculatePathDistance().
int CvMap::askStepFinder(CvPlot* pSource, CvPlot* pDest)
{
#ifdef BRIDGED_PROFILE
	static BridgedProfileSample kSample = { "step distance: asked of the exe" };
	BridgedProfileManual kTime(&kSample);
#endif

	if (gDLL->getFAStarIFace()->GeneratePath(&GC.getStepFinder(), pSource->getX_INLINE(), pSource->getY_INLINE(), pDest->getX_INLINE(), pDest->getY_INLINE(), false, 0, true))
	{
		FAStarNode* pNode = gDLL->getFAStarIFace()->GetLastNode(&GC.getStepFinder());

		if (pNode != NULL)
		{
			return pNode->m_iData1;
		}
	}

	return -1; // no passable path exists
}


int CvMap::calculatePathDistance(CvPlot *pSource, CvPlot *pDest)
{
	if (pSource == NULL || pDest == NULL)
	{
		return -1;
	}

	// see CvShadow.h: what the exe's step finder answers depends on the requests before, so
	// a shadow decision may not ask it, and gets the distance in a straight line
	SHADOW_EXE(stepDistance(pSource->getX_INLINE(), pSource->getY_INLINE(), pDest->getX_INLINE(), pDest->getY_INLINE()));

	FAssert(!BridgedThreads::isWorkerThread());

	const int iSource = plotNumINLINE(pSource->getX_INLINE(), pSource->getY_INLINE());
	const int iDest = plotNumINLINE(pDest->getX_INLINE(), pDest->getY_INLINE());

	noteStepStart(iSource);

	if (m_bStepRunUnkept)
	{
		return askStepFinder(pSource, pDest);
	}

	if (((int)m_aiStepStockDests.size()) >= STEP_REQUESTS_MAX)
	{
		// long enough: no more of this run is listed or kept
		matchStockStepFinder(iSource);
		endStepRunKeeping();
		return askStepFinder(pSource, pDest);
	}

	if (!m_bStepRunLive)
	{
		const int iRun = findStepRun(iDest);

		if (iRun != -1)
		{
			StepRun& kRun = (*m_paStepRuns)[iRun];
			int iDistance = kRun.aiDistances[m_aiStepStockDests.size()];
			m_iStepRunFollowed = iRun;
			kRun.uiLastUse = ++m_uiStepUse;

#ifdef BRIDGED_PROFILE
			if (isStepDistanceVerify())
			{
				static BridgedProfileSample aSamples[2] = { { "step distance verify: kept distances checked" }, { "step distance verify: KEPT DISTANCE DIFFERS" } };
				const int iExeDistance = askStepFinder(pSource, pDest);
				bridgedProfileAdd(&aSamples[(iExeDistance == iDistance) ? 0 : 1], 0);
				iDistance = iExeDistance;
			}
			else
#endif
			{
#ifdef BRIDGED_PROFILE
				static BridgedProfileSample kSample = { "step distance: kept" };
				bridgedProfileAdd(&kSample, 0);
#endif
				// the exe's step finder now lacks a search the stock game's has made
				m_bStepExeAsStock = false;
			}

			m_aiStepStockDests.push_back(iDest);
			m_aiStepStockDistances.push_back(iDistance);
			return iDistance;
		}

		// No kept run goes on this way: the exe's from here.
		matchStockStepFinder(iSource);
		m_bStepRunLive = true;

		std::vector<StepRun>& aRuns = *m_paStepRuns;
		if ((m_iStepRunFollowed == -1) || (aRuns[m_iStepRunFollowed].aiDests.size() != m_aiStepStockDests.size()))
		{
			// kept as a run of its own, in place of the one longest unused if there are enough
			if (((int)aRuns.size()) < STEP_RUNS_PER_START)
			{
				aRuns.push_back(StepRun());
				m_iStepRunFollowed = ((int)aRuns.size()) - 1;
			}
			else
			{
				m_iStepRunFollowed = 0;
				for (int iI = 1; iI < (int)aRuns.size(); iI++)
				{
					if (aRuns[iI].uiLastUse < aRuns[m_iStepRunFollowed].uiLastUse)
					{
						m_iStepRunFollowed = iI;
					}
				}
			}
			aRuns[m_iStepRunFollowed].aiDests = m_aiStepStockDests;
			aRuns[m_iStepRunFollowed].aiDistances = m_aiStepStockDistances;
		}
		// otherwise the run followed ends here, and this one is that run going on
	}

	const int iDistance = askStepFinder(pSource, pDest);

	StepRun& kRun = (*m_paStepRuns)[m_iStepRunFollowed];
	kRun.aiDests.push_back(iDest);
	kRun.aiDistances.push_back(iDistance);
	kRun.uiLastUse = ++m_uiStepUse;

	m_aiStepStockDests.push_back(iDest);
	m_aiStepStockDistances.push_back(iDistance);

	return iDistance;
}


bool CvMap::generateStepPath(CvPlot* pSource, CvPlot* pDest)
{
	SHADOW_EXE(false);	// see CvShadow.h
	FAssert(pSource != NULL);
	FAssert(pDest != NULL);
	FAssert(!BridgedThreads::isWorkerThread());

	const int iSource = plotNumINLINE(pSource->getX_INLINE(), pSource->getY_INLINE());

	noteStepStart(iSource);
	matchStockStepFinder(iSource);

	bool bFound = gDLL->getFAStarIFace()->GeneratePath(&GC.getStepFinder(), pSource->getX_INLINE(), pSource->getY_INLINE(), pDest->getX_INLINE(), pDest->getY_INLINE(), false, 0, true);

#ifdef BRIDGED_PROFILE
	// The exe has made every search the stock game's has. Would a reset one given the run's
	// requests have found the same path?
	if (isStepDistanceVerify() && !m_bStepRunUnkept)
	{
		static BridgedProfileSample aSamples[2] = { { "step path verify: paths checked" }, { "step path verify: PATH DIFFERS AFTER A RESET" } };
		std::vector<int> aiPath;
		std::vector<int> aiPathAgain;
		if (bFound)
		{
			stepFinderPath(*this, aiPath);
		}

		m_bStepExeAsStock = false;
		matchStockStepFinder(iSource);
		const bool bFoundAgain = gDLL->getFAStarIFace()->GeneratePath(&GC.getStepFinder(), pSource->getX_INLINE(), pSource->getY_INLINE(), pDest->getX_INLINE(), pDest->getY_INLINE(), false, 0, true);
		if (bFoundAgain)
		{
			stepFinderPath(*this, aiPathAgain);
		}

		bridgedProfileAdd(&aSamples[((bFound == bFoundAgain) && (aiPath == aiPathAgain)) ? 0 : 1], 0);
		bFound = bFoundAgain;
	}
#endif

	// this search is in the step finder now, and no kept run has one like it
	if (!m_bStepRunUnkept)
	{
		endStepRunKeeping();
	}

	return bFound;
}

//
// read object from a stream
// used during load
//
void CvMap::read(FDataStreamBase* pStream)
{
	CvMapInitData defaultMapData;

	// Init data before load
	reset(&defaultMapData);

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(&m_iGridWidth);
	pStream->Read(&m_iGridHeight);
	pStream->Read(&m_iLandPlots);
	pStream->Read(&m_iOwnedPlots);
	pStream->Read(&m_iTopLatitude);
	pStream->Read(&m_iBottomLatitude);
	pStream->Read(&m_iNextRiverID);

	pStream->Read(&m_bWrapX);
	pStream->Read(&m_bWrapY);

	FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated");
	pStream->Read(GC.getNumBonusInfos(), m_paiNumBonus);
	pStream->Read(GC.getNumBonusInfos(), m_paiNumBonusOnLand);

	if (numPlotsINLINE() > 0)
	{
		m_pMapPlots = new CvPlot[numPlotsINLINE()];
		int iI;
		for (iI = 0; iI < numPlotsINLINE(); iI++)
		{
			m_pMapPlots[iI].read(pStream);
		}
	}

	// call the read of the free list CvArea class allocations
	ReadStreamableFFreeListTrashArray(m_areas, pStream);

	setup();
	// the plots' owners and unit lists were read without going through setOwner() and addUnit()
	m_bTeamIndexDirty = true;
	// and their areas, bonuses and routes without going through setArea(), setBonusType() and
	// setRouteType()
	m_bAreaPlotsDirty = true;
	m_bBonusPlotsDirty = true;
	m_bCoastDirty = true;
	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		noteRoute(m_pMapPlots[iI].getRouteType(), m_pMapPlots[iI].isWater());
	}
	setFoundValuesAllDirty();
	m_bSeasDirty = true;
}

// save object to a stream
// used during save
//
void CvMap::write(FDataStreamBase* pStream)
{
	CvDecisionQueue::settle();	// the work ahead in the background stopped, and what it kept done, first

	uint uiFlag=0;
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(m_iGridWidth);
	pStream->Write(m_iGridHeight);
	pStream->Write(m_iLandPlots);
	pStream->Write(m_iOwnedPlots);
	pStream->Write(m_iTopLatitude);
	pStream->Write(m_iBottomLatitude);
	pStream->Write(m_iNextRiverID);

	pStream->Write(m_bWrapX);
	pStream->Write(m_bWrapY);

	FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated");
	pStream->Write(GC.getNumBonusInfos(), m_paiNumBonus);
	pStream->Write(GC.getNumBonusInfos(), m_paiNumBonusOnLand);

	int iI;	
	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		m_pMapPlots[iI].write(pStream);
	}

	// call the read of the free list CvArea class allocations
	WriteStreamableFFreeListTrashArray(m_areas, pStream);
}


//
// used for loading WB maps
//
void CvMap::rebuild(int iGridW, int iGridH, int iTopLatitude, int iBottomLatitude, bool bWrapX, bool bWrapY, WorldSizeTypes eWorldSize, ClimateTypes eClimate, SeaLevelTypes eSeaLevel, int iNumCustomMapOptions, CustomMapOptionTypes * aeCustomMapOptions)
{
	CvMapInitData initData(iGridW, iGridH, iTopLatitude, iBottomLatitude, bWrapX, bWrapY);

	// Set init core data
	GC.getInitCore().setWorldSize(eWorldSize);
	GC.getInitCore().setClimate(eClimate);
	GC.getInitCore().setSeaLevel(eSeaLevel);
	GC.getInitCore().setCustomMapOptions(iNumCustomMapOptions, aeCustomMapOptions);

	// Init map
	init(&initData);
}


//////////////////////////////////////////////////////////////////////////
// Protected Functions...
//////////////////////////////////////////////////////////////////////////

void CvMap::calculateAreas()
{
	PROFILE("CvMap::calculateAreas");
	CvPlot* pLoopPlot;
	CvArea* pArea;
	int iArea;
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		pLoopPlot = plotByIndexINLINE(iI);
		gDLL->callUpdater();
		FAssertMsg(pLoopPlot != NULL, "LoopPlot is not assigned a valid value");

		if (pLoopPlot->getArea() == FFreeList::INVALID_INDEX)
		{
			pArea = addArea();
			pArea->init(pArea->getID(), pLoopPlot->isWater());

			iArea = pArea->getID();

			pLoopPlot->setArea(iArea);

			gDLL->getFAStarIFace()->GeneratePath(&GC.getAreaFinder(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), -1, -1, pLoopPlot->isWater(), iArea);
		}
	}
}


// Private Functions...
//
// The team index.
//
// For each plot the map keeps words with a bit per team: the teams with a unit there that
// can attack, the same again by how far such a unit can reach, and the team that owns the
// plot. For each block of 8 x 8 plots it keeps the teams with an attacking unit and the
// teams owning a plot anywhere in the block, and how many units of any kind are in it.
//
// CvPlayerAI::AI_getPlotDanger() counts the enemy units in range that could attack a plot
// and adds the border danger. Nearly always both are nothing, and isTeamAttackerNear() and
// isTeamBorderNear() can say so from a few block words, or failing that from the plot
// words, without walking unit lists. They answer "no" only when the scan would find
// nothing; they may answer "yes" when it would still count nothing, since they do not test
// whether a unit is visible or can enter the plot.
//
// Only units that can attack are indexed. A unit of an always-hostile type also counts
// for the barbarian team: it is an enemy to every team but its own, and every team is at
// war with the barbarians. A unit's reach is its base moves, plus one if its plot has a
// route, which is at least what AI_getPlotDanger() allows it when it tests moves.
//
// CvPlot::addUnit(), removeUnit(), setOwner() and setRouteType() and
// CvUnit::changeExtraMoves() keep the index. Anything else that changes what a unit or
// plot counts as must call setTeamIndexDirty(), and the index is rebuilt at the next
// question: loading a game, a player changing team, a team's extra moves changing, and a
// unit gaining or losing the ability to attack.
//
// The count of all units is for getPlotsWithUnits(): CvPlayerAI::AI_countNumAreaHostileUnits()
// and CvTeam::countEnemyDangerByArea() count units that need not be able to attack, on plots
// picked by owner, and most blocks have no unit or no plot of such an owner. It is not kept
// by team: which team a unit fights for can depend on the plot it is on.
//
// Blocks and plots do not depend on each other and a question only reads them, so a clean
// index can be read from several threads at once.
//
//
// The dirty bits for the city-site scores the players keep: see
// CvPlayerAI::AI_refreshFoundValues(), which lists what a score is worked out from and which
// call here covers each input.
//
// A plot has two bits for each player. The first says that something the plot's score reads
// may have changed, so it is scored again. The second says that only something its count of
// deadlocked bonuses reads may have changed, which reaches much further than the rest of the
// score; then the count is taken again and the plot is scored only if it differs.
//
// The bits exist once a player has asked for them, and they start out all set.
//
void CvMap::ensureFoundValueDirtyBits()
{
	FAssert(MAX_PLAYERS <= 64);	// one bit per player

	if ((int)m_aiFoundScoreDirty.size() != numPlotsINLINE())
	{
		m_aiFoundScoreDirty.assign(numPlotsINLINE(), ~0ULL);
		m_aiFoundDeadlockDirty.assign(numPlotsINLINE(), ~0ULL);
	}
}


// Every plot, for every player.
void CvMap::setFoundValuesAllDirty()
{
	m_aiFoundScoreDirty.clear();
	m_aiFoundDeadlockDirty.clear();
}


void CvMap::setFoundValuesDirty(PlayerTypes ePlayer)
{
	const unsigned long long uiPlayer = (1ULL << ePlayer);

	for (size_t i = 0; i < m_aiFoundScoreDirty.size(); i++)
	{
		m_aiFoundScoreDirty[i] |= uiPlayer;
	}
}


void CvMap::setFoundValuesDirtyInArea(PlayerTypes ePlayer, int iArea)
{
	const unsigned long long uiPlayer = (1ULL << ePlayer);

	for (size_t i = 0; i < m_aiFoundScoreDirty.size(); i++)
	{
		if (m_pMapPlots[i].getArea() == iArea)
		{
			m_aiFoundScoreDirty[i] |= uiPlayer;
		}
	}
}


//
// Something about pPlot has changed that the score of a plot within iScoreRange reads, or
// that the deadlocked-bonus count of a plot within iDeadlockRange reads (-1 for neither).
//
void CvMap::foundValuesChanged(const CvPlot* pPlot, int iScoreRange, int iDeadlockRange)
{
	if (m_aiFoundScoreDirty.empty())
	{
		return;	// nobody keeps scores yet
	}

	const int iRange = std::max(iScoreRange, iDeadlockRange);

	if ((iRange < 0) || (iRange > TEAM_INDEX_MAX_RANGE))
	{
		FAssert(iRange < 0);
		return;
	}

	int aiMapX[(2 * TEAM_INDEX_MAX_RANGE) + 1];
	int aiRowStart[(2 * TEAM_INDEX_MAX_RANGE) + 1];
	getWindowCoords(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iRange, aiMapX, aiRowStart);

	const int iWidth = (2 * iRange) + 1;

	for (int iRow = 0; iRow < iWidth; iRow++)
	{
		if (aiRowStart[iRow] < 0)
		{
			continue;
		}

		const int iRowDistance = abs(iRow - iRange);

		for (int iColumn = 0; iColumn < iWidth; iColumn++)
		{
			if (aiMapX[iColumn] < 0)
			{
				continue;
			}

			const int iPlot = aiRowStart[iRow] + aiMapX[iColumn];
			const int iDistance = std::max(iRowDistance, abs(iColumn - iRange));

			if (iDistance <= iScoreRange)
			{
				m_aiFoundScoreDirty[iPlot] = ~0ULL;
			}

			if (iDistance <= iDeadlockRange)
			{
				m_aiFoundDeadlockDirty[iPlot] = ~0ULL;
			}
		}
	}
}


void CvMap::setTeamIndexDirty()
{
	m_bTeamIndexDirty = true;
}


// The teams with a unit on the plot that can attack; puiReachTeams gets TEAM_REACH_WORDS words.
unsigned long long CvMap::calculatePlotUnitTeams(const CvPlot* pPlot, unsigned long long* puiReachTeams, unsigned long long* puiAllTeams) const
{
	unsigned long long uiTeams = 0;
	unsigned long long uiAllTeams = 0;
	const int iRouteReach = (pPlot->isRoute() ? 1 : 0);
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();

	for (int iI = 0; iI < TEAM_REACH_WORDS; iI++)
	{
		puiReachTeams[iI] = 0;
	}

	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit != NULL)
		{
			uiAllTeams |= (1ULL << pLoopUnit->getTeam());

			// to other teams such a unit can count as the barbarians' (CvUnit::getCombatOwner())
			if (pLoopUnit->getUnitInfo().isAlwaysHostile())
			{
				uiAllTeams |= (1ULL << BARBARIAN_TEAM);
			}
		}

		if ((pLoopUnit != NULL) && pLoopUnit->canAttack())
		{
			unsigned long long uiUnitTeams = (1ULL << pLoopUnit->getTeam());

			if (pLoopUnit->getUnitInfo().isAlwaysHostile())
			{
				uiUnitTeams |= (1ULL << BARBARIAN_TEAM);
			}

			uiTeams |= uiUnitTeams;

			const int iReach = std::min((int)TEAM_REACH_WORDS, pLoopUnit->baseMoves() + iRouteReach);

			for (int iI = 0; iI < iReach; iI++)
			{
				puiReachTeams[iI] |= uiUnitTeams;
			}
		}
	}

	*puiAllTeams = uiAllTeams;
	return uiTeams;
}


//
// Every plot eTeam owns, found from the blocks the team index says it owns plots in rather
// than by looking at the whole map. The order is by block, not by plot index.
//
void CvMap::getTeamOwnedPlots(TeamTypes eTeam, std::vector<CvPlot*>& apPlots) const
{
	apPlots.clear();

	if ((eTeam < 0) || (eTeam >= MAX_TEAMS))
	{
		return;
	}

	if (m_bTeamIndexDirty)
	{
		rebuildTeamIndex();
	}

	const unsigned long long uiTeam = (1ULL << eTeam);
	const int iBlockSize = (1 << TEAM_BLOCK_SHIFT);
	const int iGridWidth = getGridWidthINLINE();
	const int iGridHeight = getGridHeightINLINE();
	const int iNumBlocks = (int)m_aiBlockOwnerTeams.size();

	for (int iBlock = 0; iBlock < iNumBlocks; iBlock++)
	{
		if ((m_aiBlockOwnerTeams[iBlock] & uiTeam) == 0)
		{
			continue;
		}

		const int iStartX = (iBlock % m_iTeamBlocksWide) * iBlockSize;
		const int iStartY = (iBlock / m_iTeamBlocksWide) * iBlockSize;
		const int iEndX = std::min(iStartX + iBlockSize, iGridWidth);
		const int iEndY = std::min(iStartY + iBlockSize, iGridHeight);

		for (int iY = iStartY; iY < iEndY; iY++)
		{
			CvPlot* pRow = &m_pMapPlots[iY * iGridWidth];

			for (int iX = iStartX; iX < iEndX; iX++)
			{
				if (pRow[iX].getTeam() == eTeam)
				{
					apPlots.push_back(&pRow[iX]);
				}
			}
		}
	}
}


//
// Every plot with a unit on it, found from the blocks that have units rather than by looking
// at the whole map; see CvMap.h for the owners. The order is by block, not by plot index.
//
void CvMap::getPlotsWithUnits(unsigned long long uiOwnerTeams, bool bAnyOwner, std::vector<CvPlot*>& apPlots) const
{
	apPlots.clear();

	if (m_bTeamIndexDirty)
	{
		rebuildTeamIndex();
	}

	const int iBlockSize = (1 << TEAM_BLOCK_SHIFT);
	const int iGridWidth = getGridWidthINLINE();
	const int iGridHeight = getGridHeightINLINE();
	const int iNumBlocks = (int)m_aiBlockAllUnits.size();

	for (int iBlock = 0; iBlock < iNumBlocks; iBlock++)
	{
		if (m_aiBlockAllUnits[iBlock] == 0)
		{
			continue;
		}

		if (!bAnyOwner && ((m_aiBlockOwnerTeams[iBlock] & uiOwnerTeams) == 0))
		{
			continue;
		}

		const int iStartX = (iBlock % m_iTeamBlocksWide) * iBlockSize;
		const int iStartY = (iBlock / m_iTeamBlocksWide) * iBlockSize;
		const int iEndX = std::min(iStartX + iBlockSize, iGridWidth);
		const int iEndY = std::min(iStartY + iBlockSize, iGridHeight);

		for (int iY = iStartY; iY < iEndY; iY++)
		{
			CvPlot* pRow = &m_pMapPlots[iY * iGridWidth];

			for (int iX = iStartX; iX < iEndX; iX++)
			{
				if (pRow[iX].getNumUnits() > 0)
				{
					apPlots.push_back(&pRow[iX]);
				}
			}
		}
	}
}


void CvMap::rebuildTeamIndex() const
{
	FAssert(MAX_TEAMS <= 64);	// one bit per team

	m_iTeamBlocksWide = (getGridWidthINLINE() + (1 << TEAM_BLOCK_SHIFT) - 1) >> TEAM_BLOCK_SHIFT;
	const int iBlocksHigh = (getGridHeightINLINE() + (1 << TEAM_BLOCK_SHIFT) - 1) >> TEAM_BLOCK_SHIFT;
	const int iNumBlocks = m_iTeamBlocksWide * iBlocksHigh;

	m_aiBlockTeamUnits.assign(iNumBlocks * MAX_TEAMS, 0);
	m_aiBlockTeamOwnedPlots.assign(iNumBlocks * MAX_TEAMS, 0);
	m_aiBlockAllUnits.assign(iNumBlocks, 0);
	m_aiBlockUnitTeams.assign(iNumBlocks, 0);
	m_aiBlockOwnerTeams.assign(iNumBlocks, 0);
	m_aiPlotUnitTeams.assign(numPlotsINLINE(), 0);
	m_aiPlotOwnerTeams.assign(numPlotsINLINE(), 0);
	m_aiPlotAllTeams.assign(numPlotsINLINE(), 0);
	m_aiPlotReachTeams.assign(numPlotsINLINE() * TEAM_REACH_WORDS, 0);

	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = plotByIndexINLINE(iI);
		const int iBlock = ((pLoopPlot->getY_INLINE() >> TEAM_BLOCK_SHIFT) * m_iTeamBlocksWide) + (pLoopPlot->getX_INLINE() >> TEAM_BLOCK_SHIFT);

		if (pLoopPlot->isOwned())
		{
			m_aiPlotOwnerTeams[iI] = (1ULL << pLoopPlot->getTeam());
			m_aiBlockTeamOwnedPlots[(iBlock * MAX_TEAMS) + pLoopPlot->getTeam()]++;
		}

		m_aiPlotUnitTeams[iI] = calculatePlotUnitTeams(pLoopPlot, &m_aiPlotReachTeams[iI * TEAM_REACH_WORDS], &m_aiPlotAllTeams[iI]);
		m_aiBlockAllUnits[iBlock] = (unsigned short)std::min((int)MAX_UNSIGNED_SHORT, m_aiBlockAllUnits[iBlock] + pLoopPlot->getNumUnits());

		CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();

		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

			if ((pLoopUnit != NULL) && pLoopUnit->canAttack())
			{
				m_aiBlockTeamUnits[(iBlock * MAX_TEAMS) + pLoopUnit->getTeam()]++;

				if (pLoopUnit->getUnitInfo().isAlwaysHostile())
				{
					m_aiBlockTeamUnits[(iBlock * MAX_TEAMS) + BARBARIAN_TEAM]++;
				}
			}
		}
	}

	for (int iBlock = 0; iBlock < iNumBlocks; iBlock++)
	{
		for (int iTeam = 0; iTeam < MAX_TEAMS; iTeam++)
		{
			if (m_aiBlockTeamUnits[(iBlock * MAX_TEAMS) + iTeam] > 0)
			{
				m_aiBlockUnitTeams[iBlock] |= (1ULL << iTeam);
			}

			if (m_aiBlockTeamOwnedPlots[(iBlock * MAX_TEAMS) + iTeam] > 0)
			{
				m_aiBlockOwnerTeams[iBlock] |= (1ULL << iTeam);
			}
		}
	}

	m_bTeamIndexDirty = false;
}


// after the plot's owner, route or unit list has changed, or a unit on it has changed its moves
// The index also has, for each plot, the teams of every unit on it, whether or not it can
// attack, with the barbarians' bit for a unit that is always hostile: other teams can see
// such a unit as the barbarians' (CvUnit::getCombatOwner()). A unit on a plot is an enemy of
// an asking unit only if the two teams are at war, or, when the asking unit is the always
// hostile one, if they differ (PUF_isEnemy()). So where the plot has no unit of the teams
// that could be, "is there an enemy unit here" needs no look at each unit: see
// CvPlot::isVisibleEnemyUnit(). While threads are at work an index that is out of date is
// not made again; the answer is then false.
bool CvMap::isNoUnitOfTeams(const CvPlot* pPlot, unsigned long long uiTeams) const
{
	if (m_bTeamIndexDirty)
	{
		if (BridgedThreads::isBurstUnderWay())
		{
			return false;
		}
		rebuildTeamIndex();
	}

	return ((m_aiPlotAllTeams[plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE())] & uiTeams) == 0);
}


// For the unit AI's searches that look at every plot within some range of a unit and want
// very few of them. The plots of the square from -iRange to iRange around the plot are gone
// through in the order those searches use (plotXY(), by column and then by row), and only
// these are given: a plot owned by one of uiOwnerTeams; a plot with a unit of one of
// uiUnitTeams (see isNoUnitOfTeams()); with bCities, a plot with a city. false if the index
// is out of date while threads are at work: nothing is given then.
bool CvMap::getRangePlots(int iX, int iY, int iRange, unsigned long long uiOwnerTeams, unsigned long long uiUnitTeams, bool bCities, std::vector<CvPlot*>& apPlots) const
{
	apPlots.clear();

	if (m_bTeamIndexDirty)
	{
		if (BridgedThreads::isBurstUnderWay())
		{
			return false;
		}
		rebuildTeamIndex();
	}

	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(iX, iY, iDX, iDY);

			if (pLoopPlot != NULL)
			{
				const int iPlot = (int)(pLoopPlot - m_pMapPlots);

				if (((m_aiPlotOwnerTeams[iPlot] & uiOwnerTeams) != 0) || ((m_aiPlotAllTeams[iPlot] & uiUnitTeams) != 0) || (bCities && pLoopPlot->isCity()))
				{
					apPlots.push_back(pLoopPlot);
				}
			}
		}
	}

	return true;
}


void CvMap::updatePlotTeams(const CvPlot* pPlot)
{
	if (!m_bTeamIndexDirty)
	{
		const int iPlot = plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());

		m_aiPlotUnitTeams[iPlot] = calculatePlotUnitTeams(pPlot, &m_aiPlotReachTeams[iPlot * TEAM_REACH_WORDS], &m_aiPlotAllTeams[iPlot]);
		m_aiPlotOwnerTeams[iPlot] = (pPlot->isOwned() ? (1ULL << pPlot->getTeam()) : 0);
	}
}


void CvMap::changeBlockTeamCount(std::vector<unsigned short>& aiCounts, std::vector<unsigned long long>& aiBlockTeams, int iX, int iY, TeamTypes eTeam, int iChange)
{
	if (m_bTeamIndexDirty || (eTeam == NO_TEAM))
	{
		return;	// nothing to keep up to date: the index will be rebuilt
	}

	const int iBlock = ((iY >> TEAM_BLOCK_SHIFT) * m_iTeamBlocksWide) + (iX >> TEAM_BLOCK_SHIFT);
	const int iIndex = (iBlock * MAX_TEAMS) + eTeam;
	const int iNewCount = aiCounts[iIndex] + iChange;

	if ((iNewCount < 0) || (iNewCount > MAX_UNSIGNED_SHORT))
	{
		// a count that cannot be right means a change went past the hooks; start again
		FAssertMsg(false, "team index count out of range");
		m_bTeamIndexDirty = true;
		return;
	}

	aiCounts[iIndex] = (unsigned short)iNewCount;

	if (iNewCount > 0)
	{
		aiBlockTeams[iBlock] |= (1ULL << eTeam);
	}
	else
	{
		aiBlockTeams[iBlock] &= ~(1ULL << eTeam);
	}
}


void CvMap::changeBlockUnits(int iX, int iY, TeamTypes eTeam, int iChange)
{
	changeBlockTeamCount(m_aiBlockTeamUnits, m_aiBlockUnitTeams, iX, iY, eTeam, iChange);
}


void CvMap::changeBlockOwnedPlots(int iX, int iY, TeamTypes eTeam, int iChange)
{
	changeBlockTeamCount(m_aiBlockTeamOwnedPlots, m_aiBlockOwnerTeams, iX, iY, eTeam, iChange);
}


// a unit of any kind has come to the plot or left it
// Seas. The game's areas say which water plots touch, but a ship can also pass through a
// city or a fort that lies between two bodies of water. A sea here is a set of plots a ship
// could possibly get about in: water plots, and land plots with a city or with an
// improvement that acts as a city, joined wherever two of them are neighbours. Whose the
// cities and forts are, borders, ice and the rule against cutting a corner between two land
// plots are all left out, so a sea is never smaller than what any ship can reach. Two plots
// in different seas therefore have no sea path between them, whoever asks.
//
// m_aiSea has the sea of each such plot and -1 for the rest of the land. It is made again,
// when next asked for, after a plot changes between land and water, a city is founded or
// removed, or a fort is built or removed. Nothing here is saved.
void CvMap::updateSeas()
{
	const int iNumPlots = numPlotsINLINE();
	std::vector<int> aiStack;

	m_aiSea.assign(iNumPlots, -1);
	m_iNumSeas = 0;

	// -2 marks a plot that belongs to some sea not yet numbered
	for (int iPlot = 0; iPlot < iNumPlots; iPlot++)
	{
		const CvPlot* pPlot = plotByIndexINLINE(iPlot);
		if (pPlot->isWater() || pPlot->isCity(true))
		{
			m_aiSea[iPlot] = -2;
		}
	}

	for (int iPlot = 0; iPlot < iNumPlots; iPlot++)
	{
		if (m_aiSea[iPlot] != -2)
		{
			continue;
		}

		const int iSea = m_iNumSeas++;
		m_aiSea[iPlot] = iSea;
		aiStack.push_back(iPlot);

		while (!aiStack.empty())
		{
			const CvPlot* pPlot = plotByIndexINLINE(aiStack.back());
			aiStack.pop_back();

			for (int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
			{
				const CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iDirection);
				if (pAdjacentPlot != NULL)
				{
					const int iAdjacent = plotNumINLINE(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE());
					if (m_aiSea[iAdjacent] == -2)
					{
						m_aiSea[iAdjacent] = iSea;
						aiStack.push_back(iAdjacent);
					}
				}
			}
		}
	}

	m_bSeasDirty = false;

#ifdef BRIDGED_PROFILE
	{
		static BridgedProfileSample kSeas = { "seas: worked out; calls = seas found" };
		bridgedProfileAdd(&kSeas, 0, m_iNumSeas);
		static BridgedProfileSample kTimes = { "seas: worked out" };
		bridgedProfileAdd(&kTimes, 0, 1);
	}
#endif
}


int CvMap::getNumSeas()
{
	if (m_bSeasDirty)
	{
		updateSeas();
	}
	return m_iNumSeas;
}


// True if no ship can get from one plot to the other: the first is in a sea, and the second
// is in another one or, being land a ship cannot stand on, has no neighbour in that sea
// (a ship can unload onto such a plot from a neighbour). False says nothing: there may or
// may not be a path. While threads are at work the seas are not made again; if they are
// out of date then, the answer is false.
bool CvMap::isSeaReachApart(const CvPlot* pFromPlot, const CvPlot* pToPlot)
{
	if (m_bSeasDirty)
	{
		if (BridgedThreads::g_lBurstActive != 0)
		{
			return false;
		}
		updateSeas();
	}

	const int iFromSea = m_aiSea[plotNumINLINE(pFromPlot->getX_INLINE(), pFromPlot->getY_INLINE())];
	if (iFromSea < 0)
	{
		return false;
	}

	const int iToSea = m_aiSea[plotNumINLINE(pToPlot->getX_INLINE(), pToPlot->getY_INLINE())];
	if (iToSea >= 0)
	{
		return (iToSea != iFromSea);
	}

	for (int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
	{
		const CvPlot* pAdjacentPlot = plotDirection(pToPlot->getX_INLINE(), pToPlot->getY_INLINE(), (DirectionTypes)iDirection);
		if (pAdjacentPlot != NULL)
		{
			if (m_aiSea[plotNumINLINE(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE())] == iFromSea)
			{
				return false;
			}
		}
	}

	return true;
}


void CvMap::changeBlockAllUnits(int iX, int iY, int iChange)
{
	if (m_bTeamIndexDirty)
	{
		return;	// nothing to keep up to date: the index will be rebuilt
	}

	const int iBlock = ((iY >> TEAM_BLOCK_SHIFT) * m_iTeamBlocksWide) + (iX >> TEAM_BLOCK_SHIFT);
	const int iNewCount = m_aiBlockAllUnits[iBlock] + iChange;

	if ((iNewCount < 0) || (iNewCount > MAX_UNSIGNED_SHORT))
	{
		// a count that cannot be right means a change went past the hooks; start again
		FAssertMsg(false, "team index unit count out of range");
		m_bTeamIndexDirty = true;
		return;
	}

	m_aiBlockAllUnits[iBlock] = (unsigned short)iNewCount;
}


//
// The blocks along one axis that the coordinates within iRange of iCenter lie in, wrapped the
// way plotXY() does. Returns how many were written to aiBlocks. The window must not be wider
// than the map.
//
// It goes from block to block, not by steps of a block's width: the last block is narrower
// when the map's size is not a multiple of 8 (a standard map is 84 x 52), so such a step can
// pass over it where the map wraps, or land off the map beyond it where it does not.
//
static int getWindowBlocks(int iCenter, int iRange, int iGridSize, bool bWrap, int iBlockShift, int* aiBlocks)
{
	int iNumBlocks = 0;
	int iD = -iRange;

	while (iD <= iRange)
	{
		const int iCoord = coordRange(iCenter + iD, iGridSize, bWrap);

		if (iCoord < 0)
		{
			iD = -iCenter;	// the first on the map
			continue;
		}

		if (iCoord >= iGridSize)
		{
			break;
		}

		const int iBlock = (iCoord >> iBlockShift);
		aiBlocks[iNumBlocks++] = iBlock;
		iD += std::min((iBlock + 1) << iBlockShift, iGridSize) - iCoord;
	}

	return iNumBlocks;
}


//
// Whether any block touched by the plots within iRange of (iX, iY), counting range the way
// plotXY() does with wrap included, has a bit of uiTeams set.
//
bool CvMap::isTeamInBlocks(const std::vector<unsigned long long>& aiBlockTeams, int iX, int iY, int iRange, unsigned long long uiTeams) const
{
	const int iWidth = (2 * iRange) + 1;

	if ((iWidth > (6 << TEAM_BLOCK_SHIFT)) || (iWidth > getGridWidthINLINE()) || (iWidth > getGridHeightINLINE()))
	{
		return true;	// a window this wide is not worth ruling out block by block
	}

	// 47 plots in a row lie in at most 7 blocks, and one more for a narrow one at the wrap
	int aiColumns[8];
	int aiRows[8];
	const int iNumColumns = getWindowBlocks(iX, iRange, getGridWidthINLINE(), isWrapXINLINE(), TEAM_BLOCK_SHIFT, aiColumns);
	const int iNumRows = getWindowBlocks(iY, iRange, getGridHeightINLINE(), isWrapYINLINE(), TEAM_BLOCK_SHIFT, aiRows);

	for (int iRow = 0; iRow < iNumRows; iRow++)
	{
		for (int iColumn = 0; iColumn < iNumColumns; iColumn++)
		{
			if ((aiBlockTeams[(aiRows[iRow] * m_iTeamBlocksWide) + aiColumns[iColumn]] & uiTeams) != 0)
			{
				return true;
			}
		}
	}

	return false;
}


//
// For a window of plots within iRange of (iX, iY): the map column of each column of the
// window and the index of the first plot of each row, or -1 where the window runs off a
// map edge that does not wrap. Both arrays need (2 * iRange) + 1 entries.
//
void CvMap::getWindowCoords(int iX, int iY, int iRange, int* aiMapX, int* aiRowStart) const
{
	const int iGridWidth = getGridWidthINLINE();
	const int iGridHeight = getGridHeightINLINE();

	for (int iD = -iRange; iD <= iRange; iD++)
	{
		const int iMapX = coordRange(iX + iD, iGridWidth, isWrapXINLINE());
		aiMapX[iD + iRange] = (((iMapX >= 0) && (iMapX < iGridWidth)) ? iMapX : -1);

		const int iMapY = coordRange(iY + iD, iGridHeight, isWrapYINLINE());
		aiRowStart[iD + iRange] = (((iMapY >= 0) && (iMapY < iGridHeight)) ? (iMapY * iGridWidth) : -1);
	}
}


//
// False only if AI_getPlotDanger() would count no unit for this plot and range, taking
// uiTeams (a bit per team) as the enemy teams: no unit of theirs that can attack stands in
// the plot's area within iRange and, when bTestMoves, close enough for its reach.
//
// A unit on the plot itself never counts, since it cannot move into the plot it is on.
//
bool CvMap::isTeamAttackerNear(const CvPlot* pPlot, int iRange, unsigned long long uiTeams, bool bTestMoves) const
{
#ifdef BRIDGED_PROFILE
	static BridgedProfileSample aSamples[3] = {
		{ "team index: no attacker in the blocks" }, { "team index: no attacker that counts on the plots" }, { "team index: attacker in reach" } };
#endif

	if ((uiTeams == 0) || (iRange <= 0))
	{
		return false;
	}

	if (iRange > TEAM_INDEX_MAX_RANGE)
	{
		return true;
	}

	if (m_bTeamIndexDirty)
	{
		rebuildTeamIndex();
	}

	if (!isTeamInBlocks(m_aiBlockUnitTeams, pPlot->getX_INLINE(), pPlot->getY_INLINE(), iRange, uiTeams))
	{
#ifdef BRIDGED_PROFILE
		bridgedProfileAdd(&aSamples[0], 0);
#endif
		return false;
	}

	int aiMapX[(2 * TEAM_INDEX_MAX_RANGE) + 1];
	int aiRowStart[(2 * TEAM_INDEX_MAX_RANGE) + 1];
	getWindowCoords(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iRange, aiMapX, aiRowStart);

	const int iArea = pPlot->getArea();
	const int iWidth = (2 * iRange) + 1;

	for (int iRow = 0; iRow < iWidth; iRow++)
	{
		if (aiRowStart[iRow] < 0)
		{
			continue;
		}

		const int iRowDistance = abs(iRow - iRange);

		for (int iColumn = 0; iColumn < iWidth; iColumn++)
		{
			if (aiMapX[iColumn] < 0)
			{
				continue;
			}

			const int iPlot = aiRowStart[iRow] + aiMapX[iColumn];
			const int iDistance = std::max(iRowDistance, abs(iColumn - iRange));
			unsigned long long uiPlotTeams;

			if (bTestMoves)
			{
				// a unit this many plots away counts only if its reach covers the distance
				uiPlotTeams = ((iDistance > 0) ? m_aiPlotReachTeams[(iPlot * TEAM_REACH_WORDS) + std::min(iDistance, (int)TEAM_REACH_WORDS) - 1] : 0);
			}
			else
			{
				uiPlotTeams = ((iDistance > 0) ? m_aiPlotUnitTeams[iPlot] : 0);
			}

			if (((uiPlotTeams & uiTeams) != 0) && (m_pMapPlots[iPlot].getArea() == iArea))
			{
#ifdef BRIDGED_PROFILE
				bridgedProfileAdd(&aSamples[2], 0);
#endif
				return true;
			}
		}
	}

#ifdef BRIDGED_PROFILE
	bridgedProfileAdd(&aSamples[1], 0);
#endif
	return false;
}


//
// Whether AI_getPlotDanger() would find border danger for this plot within iRange, taking
// uiTeams (a bit per team) as the enemy teams: a plot of theirs in the same area one plot
// away, or two plots away with a route on it.
//
bool CvMap::isTeamBorderNear(const CvPlot* pPlot, int iRange, unsigned long long uiTeams) const
{
	iRange = std::min(iRange, 2);

	if ((uiTeams == 0) || (iRange <= 0))
	{
		return false;
	}

	if (m_bTeamIndexDirty)
	{
		rebuildTeamIndex();
	}

	if (!isTeamInBlocks(m_aiBlockOwnerTeams, pPlot->getX_INLINE(), pPlot->getY_INLINE(), iRange, uiTeams))
	{
		return false;
	}

	int aiMapX[5];
	int aiRowStart[5];
	getWindowCoords(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iRange, aiMapX, aiRowStart);

	const int iArea = pPlot->getArea();
	const int iWidth = (2 * iRange) + 1;

	for (int iRow = 0; iRow < iWidth; iRow++)
	{
		if (aiRowStart[iRow] < 0)
		{
			continue;
		}

		const int iRowDistance = abs(iRow - iRange);

		for (int iColumn = 0; iColumn < iWidth; iColumn++)
		{
			if (aiMapX[iColumn] < 0)
			{
				continue;
			}

			const int iPlot = aiRowStart[iRow] + aiMapX[iColumn];

			if ((m_aiPlotOwnerTeams[iPlot] & uiTeams) != 0)
			{
				const int iDistance = std::max(iRowDistance, abs(iColumn - iRange));
				const CvPlot& kLoopPlot = m_pMapPlots[iPlot];

				if ((iDistance > 0) && (kLoopPlot.getArea() == iArea) && ((iDistance == 1) || kLoopPlot.isRoute()))
				{
					return true;
				}
			}
		}
	}

	return false;
}
