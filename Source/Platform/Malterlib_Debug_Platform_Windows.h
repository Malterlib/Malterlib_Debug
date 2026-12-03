// Copyright © Unbroken AB
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include <Mib/Core/Core>
#include <Mib/Debug/Debug>
#include <Mib/Core/PlatformSpecific/WindowsString>
#include <Mib/Core/PlatformSpecific/WindowsRegistry>
#include <Mib/Process/ProcessLaunch>

#include "Malterlib_Debug_Platform_Windows_StackTrace.h"

#pragma warning(disable:4091)
#include <Windows.h>
#include <DbgHelp.h>

namespace NMib
{
	namespace NDebug
	{
		namespace NPlatform
		{
			struct CSubSystem_Debug_Platform_Windows : public NMib::CSubSystem
			{
				struct CExceptionMemoryData;

				struct CExceptionFilterPoller : public NMib::NThread::CThread
				{
					CExceptionFilterPoller();
					~CExceptionFilterPoller();

					virtual NStr::CStr f_GetThreadName();
					inline_never void f_PollFilter();
					aint f_Main();

					CSubSystem_Debug_Platform_Windows *m_pSystem;
				};

				CSubSystem_Debug_Platform_Windows();
				~CSubSystem_Debug_Platform_Windows();

				void f_DestroyThreadSpecific() override;
				void f_EnableCrashDumps();

				void f_EnableCrashDumpCaches();
				void f_GenerateCrashDump(NStr::CStr const &_Message, NStr::CStr const &_ExtraLog, NContainer::TCVector<NMib::NStr::CStr> &_GeneratedLogs, bool _bDisplayGUI);
				void f_GenerateMemoryDump
					(
						NMib::NContainer::TCVector<void *, NMemory::CAllocator_NonTrackedHeap> const &_Locations
						, NMib::NContainer::TCVector<umint, NMib::NMemory::CAllocator_NonTrackedHeap> const &_Sizes
					)
				;

				void f_SetCrashDumpUserNotifyFunction(NSys::FCrashDumpUserNotify *_fCrashDumpUserNotify);
				void f_SetCrashDumpUserNotifyFormats
					(
						NStr::CStrNonTracked const &_CustomMessage
						, NStr::CStrNonTracked const &_CanContinueMessage
						, NStr::CStrNonTracked const &_NoContinueMessage
					)
				;

				static NStr::CStr fs_FixLineEndings(NStr::CStr const &_In);
				NStr::CStrNonTracked f_DumpObjects();
				NStr::CStrNonTracked f_DumpModules();
				uint32 f_GetRandom();

				static NStr::CStrNonTracked fs_FormatTimeFileName(NTime::CTime const &_Time);
				static bool fs_CheckAccessRights(NStr::CStrNonTracked &_Path);

				void f_InstallExceptionFilterCallback(bool _bDoInstall);
				void f_UninstallExceptionFilterCallback();
				void f_UndecorateName(ch8 const *_pName, NStr::CStr &_Destination);
				void f_UndecorateName(ch8 const *_pName, NStr::CStrNonTracked &_Destination);
				void f_UndecorateName(ch8 const *_pName, ch8 *_pDestination, umint _MaxLen);
				CStackTraceInfo *f_AquireStackTraceInfo(CMibCodeAddress _pAddress);
				void f_ReleaseStackTraceInfo(CStackTraceInfo *_pInfo);

				static constexpr aint mc_WindowCache = 10;

				NSys::FCrashDumpUserNotify *m_fCrashDumpUserNotifyFunction;

				NStr::CStrNonTracked m_CrashDumpUserNotifyFormat_CustomMessage;
				NStr::CStrNonTracked m_CrashDumpUserNotifyFormat_CanContinueMessage;
				NStr::CStrNonTracked m_CrashDumpUserNotifyFormat_NoContinueMessage;
				NThread::CMutual m_DumpExceptionInfoLock;
				NStr::CStrNonTracked m_DumpMetadataTemplate;

				NThread::CMutual m_RandomLock;
				NMisc::CAutoRandom m_Random;

				HWND m_CacheWindows[mc_WindowCache];

				LPTOP_LEVEL_EXCEPTION_FILTER m_fPrevExceptionFilter;
				bool m_bPollCheckExceptionFilter;
				aint m_bPollCheckExceptionFilterTimes;
				void *m_pDllNotificationCookie;
				CExceptionFilterPoller m_ExceptionFilterPoller;
				NAtomic::TCAtomic<smint> m_bExceptionFilterPollerInstalled;
				CStackTraceContext m_StackTrace;

			private:
				static LONG fsp_ExceptionGenerateHandler(struct _EXCEPTION_POINTERS *_pExceptionInfo, void *_pData);
				static LONG fsp_ExceptionGenerateHandlerMemory(struct _EXCEPTION_POINTERS *_pExceptionInfo, void *_pData);

				static LONG WINAPI fsp_UnhandledException(struct _EXCEPTION_POINTERS *_pExceptionInfo);

				static LONG WINAPI fsp_DumpExceptionInformation
					(
						struct _EXCEPTION_POINTERS *_pExceptionInfo
						, NStr::CStr const &_Message
						, NStr::CStr const &_ExtraLog
						, NContainer::TCVector<NMib::NStr::CStr> *_pGeneratedLogs
						, bool _bDisplayGUI
					)
				;
				static BOOL CALLBACK fsp_DumpExceptionMemoryCallback(PVOID _pParam, PMINIDUMP_CALLBACK_INPUT const _pInput, PMINIDUMP_CALLBACK_OUTPUT _pOutput);
				static LONG WINAPI fsp_DumpExceptionMemory(struct _EXCEPTION_POINTERS *_pExceptionInfo, CExceptionMemoryData *_pExceptionMemoryData);
			};

			CSubSystem_Debug_Platform_Windows &fg_Debug_Platfrom_Windows();
			bool fg_HasInteractiveWindowStation();
		}
	}
}

