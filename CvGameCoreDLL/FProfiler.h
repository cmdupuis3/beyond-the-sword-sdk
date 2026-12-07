// ---------------------------------------------------------------------------------------------------
// FProfiler - DLL wrapper to FireEngine/FProfiler.cpp
//
// Author: tomw
//---------------------------------------------------------------------------------------------------------------------

#ifndef	__PROFILE_H__
#define __PROFILE_H__
#pragma once


#include "CvDLLEntityIFaceBase.h"
#include "CvDLLUtilityIFaceBase.h"
#include "CvGlobals.h"	// for gDLL

// The path named by the environment variable szName (BRIDGED_PROFILE_LOG, BRIDGED_PGO_RAW) or,
// when it is not set, by the file <szName>.txt next to this DLL; NULL if neither. See
// CvGameCoreDLL.cpp.
const char* bridgedEnvPath(const char* szName);

#ifndef FINAL_RELEASE
#ifndef FP_PROFILE_ENABLE 
	#define FP_PROFILE_ENABLE 
#endif
#endif

//NOTE: This struct must be identical ot the same struct in  FireEngine/FProfiler.h
//---------------------------------------------------------------------------------------------------------------------
struct ProfileSample
{
	ProfileSample(char *name)					{ strcpy(Name, name); Added=false; Parent=-1; }

	char	Name[256];						// Name of sample;

	unsigned int	ProfileInstances;		// # of times ProfileBegin Called
	int				OpenProfiles;			// # of time ProfileBegin called w/o ProfileEnd
	double			StartTime;				// The current open profile start time
	double			Accumulator;			// All samples this frame added together

	double			ChildrenSampleTime;		// Time taken by all children
	unsigned int	NumParents;				// Number of profile Parents
	bool			Added;					// true when added to the list
	int				Parent;
};

//---------------------------------------------------------------------------------------------------------------------
// Allows us to Profile based on Scope, to limit intrusion into code.
// Simply use PROFLE("funcname") instead having to insert begin()/end() pairing
class CProfileScope
{
public:
	CProfileScope() { bValid= false;};
	CProfileScope(ProfileSample *pSample)
	{
		m_pSample = pSample;
		bValid = true;
		gDLL->BeginSample(m_pSample);
	};
	~CProfileScope()
	{
		if(bValid )
		{
			gDLL->EndSample(m_pSample);
			bValid = false;
		}	
	};

private:
	bool bValid;
	ProfileSample *m_pSample;
};

//---------------------------------------------------------------------------------------------------------------------

#ifdef BRIDGED_PROFILE
// In-DLL profiler. The exe's profiler (gDLL->BeginSample) only draws on screen in debug
// builds, so with BRIDGED_PROFILE the same PROFILE scopes are timed here instead and
// written to the file named by the BRIDGED_PROFILE_LOG environment variable.
// Single-threaded: the current-sample pointer is one global.
struct BridgedProfileSample
{
	const char* szName;					// may point at a stack buffer; valid only until first use
	unsigned long long uiTicks;			// inclusive; counted for the outermost entry only
	unsigned long long uiChildTicks;	// spent in samples opened inside this one
	unsigned long long uiStart;			// PROFILE_BEGIN / PROFILE_END only
	BridgedProfileSample* pParent;		// PROFILE_BEGIN / PROFILE_END only
	BridgedProfileSample* pNext;		// registry of samples that have run
	unsigned int uiCalls;
	int iOpen;							// recursion depth
	bool bRegistered;
	char szNameCopy[64];				// taken from szName when the sample first runs
};

extern BridgedProfileSample* g_pBridgedProfileCurrent;

// A worker thread of a burst does not take part: the current-sample pointer and the counts
// are the main thread's (see BridgedThreads.h). Its time shows in the scope the main thread
// has open around the burst.
namespace BridgedThreads
{
	bool isWorkerThread();
	extern volatile long g_lBurstActive;
}
inline bool bridgedProfileOnWorker()
{
	return (BridgedThreads::g_lBurstActive != 0) && BridgedThreads::isWorkerThread();
}
void bridgedProfileRegister(BridgedProfileSample* pSample);
void bridgedProfileTurn(int iGameTurn);	// call once per game turn; writes the log
// For CvGame::update(), on its way in and out and for each time the exe had the thread: see
// "Where the exe's time goes" in CvGameCoreDLL.cpp.
void bridgedProfileExeHasThread(bool bExe);
void bridgedProfileExeFrame(int iGameTurn, int iUnits, unsigned int uiCallMs, unsigned long long uiExeTicks);

inline unsigned long long bridgedProfileTicks()
{
	return __builtin_ia32_rdtsc();
}

inline BridgedProfileSample* bridgedProfileEnter(BridgedProfileSample* pSample)
{
	if (bridgedProfileOnWorker())
	{
		return NULL;
	}
	if (!pSample->bRegistered)
	{
		bridgedProfileRegister(pSample);
	}
	BridgedProfileSample* pParent = g_pBridgedProfileCurrent;
	g_pBridgedProfileCurrent = pSample;
	pSample->iOpen++;
	return pParent;
}

inline void bridgedProfileLeave(BridgedProfileSample* pSample, BridgedProfileSample* pParent, unsigned long long uiStart)
{
	if (bridgedProfileOnWorker())
	{
		return;
	}
	const unsigned long long uiElapsed = bridgedProfileTicks() - uiStart;
	pSample->uiCalls++;
	if (--pSample->iOpen == 0)
	{
		pSample->uiTicks += uiElapsed;
	}
	if (pParent != NULL && pParent != pSample)
	{
		pParent->uiChildTicks += uiElapsed;
	}
	g_pBridgedProfileCurrent = pParent;
}

// For counts and timings taken by hand rather than through a scope.
inline void bridgedProfileAdd(BridgedProfileSample* pSample, unsigned long long uiTicks, unsigned int uiCalls = 1)
{
	if (bridgedProfileOnWorker())
	{
		return;
	}
	if (!pSample->bRegistered)
	{
		bridgedProfileRegister(pSample);
	}
	pSample->uiTicks += uiTicks;
	pSample->uiCalls += uiCalls;
}
// Times a stretch of code into a sample chosen at run time. Unlike a scope it does not take
// part in the parent and child bookkeeping, so the time also stays in whatever scope is open.
class BridgedProfileManual
{
public:
	BridgedProfileManual(BridgedProfileSample* pSample) : m_pSample(pSample), m_uiStart(bridgedProfileTicks()) {}
	~BridgedProfileManual() { bridgedProfileAdd(m_pSample, bridgedProfileTicks() - m_uiStart); }

private:
	BridgedProfileSample* m_pSample;
	unsigned long long m_uiStart;
};

// Above 0 while Python is being run for the DLL: see PLOT_GROUP_CAUSE.
extern int g_iBridgedPythonDepth;

class BridgedPythonDepth
{
public:
	BridgedPythonDepth() { g_iBridgedPythonDepth++; }
	~BridgedPythonDepth() { g_iBridgedPythonDepth--; }
};

// The row for a Python function the DLL calls, made the first time it is asked for. Its
// name is szKind, then the module without "Cv" and "Interface", then the function:
// "python: Game.doGrowth" for CvGameInterface.doGrowth(). With an empty module it is szKind
// and szName only, as for "python event: unitMove".
BridgedProfileSample* bridgedProfilePythonSample(const char* szKind, const char* szModule, const char* szName);

// Times one call of CvDLLPythonIFaceBase::callFunction() into the row of the function
// called: see the callFunction macro at the end of CvDLLPythonIFaceBase.h. The time also
// stays in whatever scope is open.
class BridgedProfilePythonCall
{
public:
	BridgedProfilePythonCall(const char* szModule, const char* szName) :
		m_szModule(szModule),
		m_pSample(bridgedProfilePythonSample("python: ", szModule, szName)),
		m_uiStart(bridgedProfileTicks()) {}
	~BridgedProfilePythonCall() { bridgedProfileAdd(m_pSample, bridgedProfileTicks() - m_uiStart); }

	const char* getModule() const { return m_szModule; }

private:
	const char* m_szModule;
	BridgedProfileSample* m_pSample;
	unsigned long long m_uiStart;
	BridgedPythonDepth m_kDepth;
};

class BridgedProfileScope
{
public:
	BridgedProfileScope(BridgedProfileSample* pSample) : m_pSample(pSample)
	{
		m_pParent = bridgedProfileEnter(pSample);
		m_uiStart = bridgedProfileTicks();
	}
	~BridgedProfileScope()
	{
		bridgedProfileLeave(m_pSample, m_pParent, m_uiStart);
	}

private:
	BridgedProfileSample* m_pSample;
	BridgedProfileSample* m_pParent;
	unsigned long long m_uiStart;
};

// What a split plot group is put down to in the rows "pg split ...": the outermost
// PLOT_GROUP_CAUSE open when CvPlotGroup::recalculatePlots() finds the group split, and
// whether Python was being run (an event or a function the DLL called).
extern const char* g_szPlotGroupCause;

class PlotGroupCause
{
public:
	PlotGroupCause(const char* szCause) : m_bSet(g_szPlotGroupCause == NULL)
	{
		if (m_bSet)
		{
			g_szPlotGroupCause = szCause;
		}
	}
	~PlotGroupCause()
	{
		if (m_bSet)
		{
			g_szPlotGroupCause = NULL;
		}
	}

private:
	bool m_bSet;
};
#define PLOT_GROUP_CAUSE(name) PlotGroupCause kPlotGroupCause(name);

#define PROFILE(name)\
	static BridgedProfileSample sample = { name };\
	BridgedProfileScope ProfileScope(&sample);

#define PROFILE_BEGIN(name)\
	static BridgedProfileSample sample__ = { name };\
	sample__.pParent = bridgedProfileEnter(&sample__);\
	sample__.uiStart = bridgedProfileTicks();
#define PROFILE_END()\
	bridgedProfileLeave(&sample__, sample__.pParent, sample__.uiStart);

#define PROFILE_FUNC()\
	static BridgedProfileSample sample = { __FUNCTION__ };\
	BridgedProfileScope ProfileScope(&sample);

#else	// BRIDGED_PROFILE

// Main Interface for Profile
#ifdef FP_PROFILE_ENABLE				// Turn Profiling On or Off .. 
#define PROFILE(name)\
	static ProfileSample sample(name);\
	CProfileScope ProfileScope(&sample);		

//BEGIN & END macros:		Only needed if you don't want to use the scope macro above. 
// Macros must be in the same scope
#define PROFILE_BEGIN(name)\
	static ProfileSample sample__(name);\
	gDLL->BeginSample(&sample__);
#define PROFILE_END()\
	gDLL->EndSample(&sample__);

#define PROFILE_FUNC()\
	static ProfileSample sample(__FUNCTION__);\
	CProfileScope ProfileScope(&sample);		

#else
#define PROFILE(name)				// Remove profiling code
#define PROFILE_BEGIN(name)
#define PROFILE_END()
#define PROFILE_FUNC()
#endif

#endif	// BRIDGED_PROFILE

#ifndef BRIDGED_PROFILE
#define PLOT_GROUP_CAUSE(name)
#endif

#ifdef BRIDGED_PGO_TRAIN
void bridgedPgoTurn(int iGameTurn);	// call once per game turn; writes the raw profile: see CvGameCoreDLL.cpp
#endif


#endif //__PROFILE_H__


