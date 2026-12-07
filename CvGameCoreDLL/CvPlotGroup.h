#pragma once

// plotGroup.h

#ifndef CIV4_PLOT_GROUP_H
#define CIV4_PLOT_GROUP_H

//#include "CvStructs.h"
#include "LinkedList.h"

class CvPlot;
class CvPlotGroup
{

public:

	CvPlotGroup();
	virtual ~CvPlotGroup();

	void init(int iID, PlayerTypes eOwner, CvPlot* pPlot);
	void uninit();
	void reset(int iID = 0, PlayerTypes eOwner = NO_PLAYER, bool bConstructorCall=false);

	void addPlot(CvPlot* pPlot);
	void removePlot(CvPlot* pPlot);
	void recalculatePlots();														

	// The group is known to be connected, so that recalculatePlots() need not flood it: see
	// CvPlotGroup.cpp. None of this is saved.
	// a trade connection of the plot may be about to change; eJoinTeam and bJoin are for
	// CvPlayer::updatePlotGroups(): the one team the change is for, and false if it is one
	// that the plot's place in a network does not turn on
	static void connectionsChanged(const CvPlot* pPlot, TeamTypes eJoinTeam = NO_TEAM, bool bJoin = true);
	static void connectionsChangedAround(const CvPlot* pPlot);	// the same for the plot and the plots next to it
	static void connectionsChangedEverywhere();					// a player changes team
	static void connectionsChangedForTeam(TeamTypes eTeam);		// war, peace, terrain or river trade, a vassal, open borders
	void forgetConnected();
	// For CvMap::combinePlotGroups(): a group joined to another stays known if both are known
	// to be connected both ways (isMergeKnown()) and the step that joins them holds both ways.
	bool isMergeKnown();
	void setMergeKnown();
	static void plotUnrevealed(const CvPlot* pPlot, TeamTypes eTeam);	// a team no longer has the plot revealed

	// For CvPlayer::updatePlotGroups(), which visits only the plots a visit may do something on:
	// the plots within iRange of pPlot are noted for every player, or for those of eTeam, and
	// what the two "forget" calls above count.
	static void notePlotJoinAround(const CvPlot* pPlot, int iRange, TeamTypes eTeam = NO_TEAM);
	static int connectionEpoch() { return s_iConnectionEpoch; }
	static int teamConnectionEpoch(TeamTypes eTeam) { return s_aiTeamConnectionEpoch[eTeam]; }
	// CvPlayer::updatePlotGroups() is checking this player's groups and visits the plots noted next: see rebuildMissedPlots()
	static void setJoinPassPlayer(PlayerTypes ePlayer) { s_eJoinPassPlayer = ePlayer; }

	int getID() const;
	void setID(int iID);

	PlayerTypes getOwner() const;
#ifdef _USRDLL
	inline PlayerTypes getOwnerINLINE() const
	{
		return m_eOwner;
	}
#endif
	int getNumBonuses(BonusTypes eBonus) const;
	bool hasBonus(BonusTypes eBonus);										
	void changeNumBonuses(BonusTypes eBonus, int iChange);

	void insertAtEndPlots(XYCoords xy);			
	CLLNode<XYCoords>* deletePlotsNode(CLLNode<XYCoords>* pNode);
	CLLNode<XYCoords>* nextPlotsNode(CLLNode<XYCoords>* pNode);
	int getLengthPlots();
	CLLNode<XYCoords>* headPlotsNode();

	// for serialization
	void read(FDataStreamBase* pStream);
	void write(FDataStreamBase* pStream);

protected:

	int m_iID;

	PlayerTypes m_eOwner;

	int* m_paiNumBonuses;

	CLinkList<XYCoords> m_plots;

	bool isKnownConnected(const CvPlot* pHead, bool bForMerge = false);
	void rebuildPlots();						// a split group: every plot is taken out and joins a group again
	bool rebuildMissedPlots(CvPlot* pHead, int iReached);		// the same for the plots the flood missed only: see CvPlotGroup.cpp
	void noteChangedPlot(int iPlotIndex);
	static void noteChangedInGroups(const CvPlot* pPlot);
	int m_iKnownEpoch;						// s_iConnectionEpoch when last found connected; -1 if not known
	int m_iKnownTeamEpoch;					// and s_aiTeamConnectionEpoch of the owner's team
	int m_iKnownHead;						// the plot the group was flooded from then
	std::vector<int> m_aiChangedPlots;		// plots whose trade connections may have changed since
	bool m_bKnownTwoWay;					// while known: every plot of the group is revealed to the owner's team
	static int s_iConnectionEpoch;
	static int s_aiTeamConnectionEpoch[MAX_TEAMS];
	static PlayerTypes s_eJoinPassPlayer;
	bool isKnown() const;
};

#endif
