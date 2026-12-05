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
	static void connectionsChanged(const CvPlot* pPlot);		// a trade connection of the plot may be about to change
	static void connectionsChangedAround(const CvPlot* pPlot);	// the same for the plot and the plots next to it
	static void connectionsChangedEverywhere();					// a player changes team
	static void connectionsChangedForTeam(TeamTypes eTeam);		// war, peace, terrain or river trade, a vassal, open borders
	void forgetConnected();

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

	bool isKnownConnected(const CvPlot* pHead);
	void noteChangedPlot(int iPlotIndex);
	int m_iKnownEpoch;						// s_iConnectionEpoch when last found connected; -1 if not known
	int m_iKnownTeamEpoch;					// and s_aiTeamConnectionEpoch of the owner's team
	int m_iKnownHead;						// the plot the group was flooded from then
	std::vector<int> m_aiChangedPlots;		// plots whose trade connections may have changed since
	static int s_iConnectionEpoch;
	static int s_aiTeamConnectionEpoch[MAX_TEAMS];
	bool isKnown() const;
};

#endif
