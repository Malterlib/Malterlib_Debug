// Copyright © Unbroken AB
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include <Mib/Core/Core>
#include "Malterlib_Debug_Platform_Linux_Symbols.h"
#include "Malterlib_Debug_Platform_Linux_SymbolsIndex.h"
#include <cxxabi.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <fcntl.h>

#include "libdwarf.h"
#include "dwarf.h"
#include <cxxabi.h>
#include <dlfcn.h>
#include <cstddef>
//#include "libelftc.h"

extern "C"
{
	module_export void nontracked_free(void *_pMemory) __THROW;
}

namespace NMib
{
	namespace NDebug
	{
		namespace NPlatform
		{
			struct CSubSystem_Debug_Platform_Linux_Symbols : public CSubSystem
			{
				~CSubSystem_Debug_Platform_Linux_Symbols();

				CSymbols m_Symbols;
			};

			CSubSystem_Debug_Platform_Linux_Symbols::~CSubSystem_Debug_Platform_Linux_Symbols()
			{
			}

			constinit TCSubSystem<CSubSystem_Debug_Platform_Linux_Symbols, ESubSystemDestruction_BeforeNonTrackedMemoryManager> g_SubSystem_Debug_Platform_Linux_Symbols = {DAggregateInit};

			CSymbols &fg_GetSymbols()
			{
				return g_SubSystem_Debug_Platform_Linux_Symbols->m_Symbols;
			}

			CLinuxStackTraceInfo::CLinuxStackTraceInfo(CSymStr &&_FuncName, CSymStr &&_ModuleName, CSymStr &&_FileName, int _iLine)
				: m_FunctionName(std::move(_FuncName))
				, m_ModuleName(std::move(_ModuleName))
				, m_FileName(std::move(_FileName))
			{
				this->m_pContext = nullptr;
				m_pFunctionName = m_FunctionName.f_GetStr();
				m_pModuleName = m_ModuleName.f_GetStr();
				m_pSourceFileName = m_FileName.f_GetStr();
				m_SourceLine = _iLine;
			}

			//
			// CSymbolsIndex Imp
			//

			CRange::CRange()
			{
			}

			CRange::CRange(CRange const &_ToCopy)
				: m_LowPC(_ToCopy.m_LowPC)
				, m_HighPC(_ToCopy.m_HighPC)
			{
			}

			CRange::CRange(CRange &&_ToMove)
				: m_LowPC(_ToMove.m_LowPC)
				, m_HighPC(_ToMove.m_HighPC)
			{
			}

			CRange::CRange(umint _Low, umint _High)
				: m_LowPC(_Low)
				, m_HighPC(_High)
			{
			}

			bool CRange::f_Contains(umint _Value) const
			{
				return (_Value >= m_LowPC) && (_Value < m_HighPC);
			}

			CUnit::CUnit()
				: m_Flags(EFlag_None)
			{
			}

			CUnit::CUnit(CUnit const &_ToCopy)
				: CRange(_ToCopy)
				, m_Flags(_ToCopy.m_Flags)
				, m_pDie(_ToCopy.m_pDie)
				, m_nLines(_ToCopy.m_nLines)
				, m_pLines(_ToCopy.m_pLines)
				, m_SortedLines(_ToCopy.m_SortedLines)
			{
			}

			CUnit::CUnit(CUnit &&_ToMove)
				: CRange(std::move(_ToMove))
				, m_Flags(_ToMove.m_Flags)
				, m_pDie(_ToMove.m_pDie)
				, m_nLines(_ToMove.m_nLines)
				, m_pLines(_ToMove.m_pLines)
				, m_SortedLines(std::move(_ToMove.m_SortedLines))
			{
			}

			CSymbolsIndex::CSymbolsIndex(char const *_pFilename, umint _BaseAddress)
				: mp_bOK(false)
				, mp_pDwarf(nullptr)
				, mp_ModuleFilename(_pFilename)
				, mp_BaseAddress(_BaseAddress)
				, mp_pElf(nullptr)
			{
				int FileDescriptor = open(_pFilename, O_RDONLY);
				if (FileDescriptor < 0)
					return;

				Dwarf_Error Error;

				if (dwarf_init(FileDescriptor, DW_DLC_READ, nullptr, nullptr, &mp_pDwarf, &Error))
				{
					mp_ErrorMessage = CSymStr::CFormat("dwarf_init: {}") << dwarf_errmsg(Error);
					return;
				}

				if (dwarf_get_elf(mp_pDwarf, &mp_pElf, &Error) != DW_DLV_OK)
				{
					mp_ErrorMessage = CSymStr::CFormat("dwarf_init: {}") << dwarf_errmsg(Error);
					return;
				}

				mp_bOK = true;

				mp_bOK = mp_bOK && fp_CollectUnits();
			}

			CSymbolsIndex::~CSymbolsIndex()
			{
				if (mp_pDwarf)
				{
					for (auto iUnit = mp_Units.f_GetIterator(); iUnit; ++iUnit)
					{
						dwarf_srclines_dealloc(mp_pDwarf, (*iUnit).m_pLines, (*iUnit).m_nLines);
						dwarf_dealloc(mp_pDwarf, (*iUnit).m_pDie, DW_DLA_DIE);
					}

					Dwarf_Error Error;
					dwarf_finish(mp_pDwarf, &Error);
				}

				if (mp_pElf)
					elf_end(mp_pElf);
			}

			bool CSymbolsIndex::f_OK() const
			{
				return mp_bOK;
			}

			CLinuxStackTraceInfo *CSymbolsIndex::f_Lookup(umint _Address)
			{
				// Dumb interval search for now.
				for (auto iUnit = mp_Units.f_GetIterator(); iUnit; ++iUnit)
				{
					if ((*iUnit).f_Contains(_Address))
					{
						// Possible match.
						Dwarf_Signed iLine = fp_LookupLineInUnit(_Address, *iUnit);
						if (iLine == -1)
							continue;

						// Match
						{
							CSymStr FunctionName;
							CSymStr ModuleName = mp_ModuleFilename;
							CSymStr FileName;
							Dwarf_Unsigned LineNumber;
							Dwarf_Error Error;

							// Get file line number
							if (dwarf_lineno((*iUnit).m_pLines[iLine], &LineNumber, &Error) != DW_DLV_OK)
								LineNumber = -1; // ?

							// Search for the filename by examining the containing line entry and
							// then searching backwards if we don't find a file source entry.
							{
								char *pFileName = nullptr;
								dwarf_linesrc((*iUnit).m_pLines[iLine], &pFileName, &Error);
								/*
								for (Dwarf_Signed iL = iLine; iL >= 0; --iL)
								Dwarf_Signed iL = iLine;
								{
									if (dwarf_linesrc((*iUnit).m_pLines[iL], const_cast<char**>(&pFileName), &Error) == DW_DLV_OK)
									{
										break;
									}
								}
								*/
								FileName = pFileName ? pFileName : "unknown";
							}

							// Find function
							CFunction const *pFunc = fp_LookupFunctionInUnit(_Address, (*iUnit));
							if (pFunc)
							{
								{
									//CDisableHeapOverrideScope Scope;
									int Status = -1;
									char *pDemangled = abi::__cxa_demangle(pFunc->m_pName, nullptr, nullptr, &Status);

									if (Status == 0)
									{
										FunctionName = pDemangled;
#ifdef _LIBCPP_BUILD_STATIC
										nontracked_free(pDemangled);
#else
										free(pDemangled);
#endif
									}
									else
										FunctionName = pFunc->m_pName;
								}
							}

							NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap> pInfo = fg_Construct
								(
									std::move(FunctionName)
									, std::move(ModuleName)
									, std::move(FileName)
									, LineNumber
								)
							;

							return pInfo.f_Detach();
						}
					}
				}

				return nullptr;
			}

			void CSymbolsIndex::f_Return(CStackTraceInfo *_pInfo)
			{
				NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap> pInfo
					= NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap>((CLinuxStackTraceInfo *)_pInfo)
				;
			}

			//
			// CSymbolsIndex Private Methods
			//

			Dwarf_Signed CSymbolsIndex::fp_LookupLineInUnit(umint _Address, CUnit const &_Unit) const
			{
				aint iLowerBound = _Unit.m_SortedLines.f_BinarySearchLowerBound
					(
						[&](CLineEntry const &_Entry, umint _ToFind)
						{
							return _Entry.m_PC <=> _ToFind;
						}
						, _Address
					)
				;

				if (iLowerBound >= 0 && iLowerBound < _Unit.m_SortedLines.f_GetLen())
				{
					aint iLine = iLowerBound;

					if (_Address < _Unit.m_SortedLines[iLine].m_PC)
					{
						if (iLine == 0)
							return -1;

						--iLine;
					}

					return _Unit.m_SortedLines[iLine].m_iLine;
				}
				else
					return -1;
			}

			CFunction const *CSymbolsIndex::fp_LookupFunctionInUnit(umint _Address, DMibReturnsPart() CUnit const &_Unit) const
			{
				if (!(_Unit.m_Flags & CUnit::EFlag_ReadFunctions))
				{
					CUnit &Unit = const_cast<CUnit &>(_Unit);
					fp_IndexUnitFunctions(Unit);
					Unit.m_Flags |= CUnit::EFlag_ReadFunctions;
				}

				aint iFunc = _Unit.m_SortedFunctions.f_BinarySearchLowerBound
					(
						[&](CFunction const &_Func, umint _Address)
						{
							return _Func.m_LowPC <=> _Address;
						}
						, _Address
					)
				;

				if (iFunc < _Unit.m_SortedFunctions.f_GetLen() && iFunc >= 0)
				{
					if (_Address < _Unit.m_SortedFunctions[iFunc].m_LowPC)
					{
						if (iFunc == 0)
							return nullptr;

						--iFunc;
					}

					if (_Unit.m_SortedFunctions[iFunc].m_HighPC > _Address)
						return &_Unit.m_SortedFunctions[iFunc];
				}

				return nullptr;
			}

			bool CSymbolsIndex::fp_CollectUnits()
			{
				int Result;
				Dwarf_Error Error;
				Dwarf_Die pDie;
				Dwarf_Die pRetDie;
				Dwarf_Half Tag;

				while ((Result = dwarf_next_cu_header_b(mp_pDwarf, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &Error)) == DW_DLV_OK)
				{
					pDie = nullptr;

					while (dwarf_siblingof(mp_pDwarf, pDie, &pRetDie, &Error) == DW_DLV_OK)
					{
						if (pDie)
							dwarf_dealloc(mp_pDwarf, pDie, DW_DLA_DIE);
						pDie = pRetDie;

						if (dwarf_tag(pDie, &Tag, &Error) != DW_DLV_OK)
						{
							dwarf_dealloc(mp_pDwarf, pDie, DW_DLA_DIE);

							mp_ErrorMessage = CSymStr::CFormat("dwarf_tag: {}") << dwarf_errmsg(Error);
							return false;
						}

						if (Tag == DW_TAG_compile_unit)
							break;
					}

					if (pDie == nullptr || Tag != DW_TAG_compile_unit)
					{
						if (pDie)
							dwarf_dealloc(mp_pDwarf, pDie, DW_DLA_DIE);

						continue;
					}

					CUnit CurUnit;
					CurUnit.m_pDie = pDie;

					Dwarf_Unsigned LowPC, HighPC;

					// If we have a low & high pc use those, otherwise just make the
					// unit span the whole space for now.
					// (This will be corrected if line info is available)
					if (dwarf_attrval_unsigned(pDie, DW_AT_low_pc, &LowPC, &Error) == DW_DLV_OK)
						CurUnit.m_LowPC = LowPC;
					else
						CurUnit.m_LowPC = 0;

					if (dwarf_attrval_unsigned(pDie, DW_AT_high_pc, &HighPC, &Error) == DW_DLV_OK)
						CurUnit.m_HighPC = HighPC;
					else
						CurUnit.m_HighPC = ~(umint)0;

					/* TODO: Currently do not handle ranges as clang is not generating them.
						Dwarf_Unsigned RangesPtr;
						if (dwarf_attrval_unsigned(pDie, DW_AT_ranges, &RangesPtr, &Error) == DW_DLV_OK)
						{
							DMibTraceRaw("\tUnit has ranges\n");
						}
						else
						{
							DMibTraceRaw("\tUnit does not have ranges\n");
						}
					*/

					if (dwarf_srclines(pDie, &CurUnit.m_pLines, &CurUnit.m_nLines, &Error) == DW_DLV_OK)
					{
						// Examine all lines to find address space range and also build sorted list of lines.

						CurUnit.m_SortedLines.f_SetLen(CurUnit.m_nLines);

						Dwarf_Addr LineAddr;
						umint nValidLines = 0;

						for (Dwarf_Signed iLine = 0; iLine < CurUnit.m_nLines; ++iLine)
						{
							if (dwarf_lineaddr(CurUnit.m_pLines[iLine], &LineAddr, &Error) == DW_DLV_OK)
							{
								CurUnit.m_SortedLines[nValidLines] = {(umint)LineAddr, (umint)iLine};
								++nValidLines;
							}
						}

						CurUnit.m_SortedLines.f_SetLen(nValidLines);

						CurUnit.m_SortedLines.f_Sort
							(
								[](CLineEntry const &_Left, CLineEntry const &_Right)
								{
									return _Left.m_PC <=> _Right.m_PC;
								}
							)
						;

						if (!CurUnit.m_SortedLines.f_IsEmpty())
						{
							CurUnit.m_LowPC = CurUnit.m_SortedLines[0].m_PC;
							CurUnit.m_HighPC = CurUnit.m_SortedLines[CurUnit.m_SortedLines.f_GetLen() - 1].m_PC;
						}

						CurUnit.m_Flags |= CUnit::EFlag_ReadLines;
					}
					else
					{
						// No line info
					}

					mp_Units.f_Insert(std::move(CurUnit));
				}

				// Reset internal CU pointer. (Not actually required by us atm)
				{
					while (Result != DW_DLV_NO_ENTRY)
					{
						if (Result == DW_DLV_ERROR)
						{
							mp_ErrorMessage = CSymStr::CFormat("dwarf_next_cu_header: {}") << dwarf_errmsg(Error);
							return false;
						}
						Result = dwarf_next_cu_header_b(mp_pDwarf, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &Error);
					}
				}
				return true;
			}

			bool CSymbolsIndex::fp_IndexUnitFunctions(CUnit &_Unit) const
			{
				Dwarf_Error Error;
				dwarf_set_cu_from_die(mp_pDwarf, _Unit.m_pDie, &Error);

				// fp_CollectFunctions(_Unit.m_pDie, _Unit);
				fp_CollectFunction(_Unit.m_pDie, _Unit);

				_Unit.m_SortedFunctions.f_Sort
					(
						[](CFunction const &_Left, CFunction const &_Right)
						{
							return _Left.m_LowPC <=> _Right.m_LowPC;
						}
					)
				;

				return true;
			}

			// Does not deallocate _pDie.
			bool CSymbolsIndex::fp_CollectFunction(Dwarf_Die _pDie, CUnit &_Unit) const
			{
				Dwarf_Half Tag;
				Dwarf_Error Error;
				Dwarf_Unsigned LowPC, HighPC;

				if (dwarf_tag(_pDie, &Tag, &Error) == DW_DLV_OK)
				{
					if (0)
					{ // DEBUG
						char const *pTagName = nullptr;
						if (dwarf_get_TAG_name(Tag, &pTagName) == DW_DLV_OK)
							DMibTrace("Tag: {}\n", pTagName);
						else
							DMibTraceRaw("Tag: <unknown>\n");
					}
					if (Tag == DW_TAG_subprogram && dwarf_attrval_unsigned(_pDie, DW_AT_low_pc, &LowPC, &Error) == DW_DLV_OK)
					{
						CFunction NewFunc;

						if (dwarf_attrval_unsigned(_pDie, DW_AT_high_pc, &HighPC, &Error) != DW_DLV_OK)
							HighPC = LowPC;

						NewFunc.m_LowPC = LowPC;
						NewFunc.m_HighPC = HighPC;
						NewFunc.m_pName = "unknown";

						Dwarf_Attribute pNameAttr, pSpecAttr;
						char *pFuncName;

						int Ret = dwarf_attr(_pDie, DW_AT_name, &pNameAttr, &Error);
						if (dwarf_attr(_pDie, DW_AT_name, &pNameAttr, &Error) == DW_DLV_OK && dwarf_formstring(pNameAttr, &pFuncName, &Error) == DW_DLV_OK)
							NewFunc.m_pName = pFuncName;
						else if (Ret == DW_DLV_ERROR)
						{
						}
						else
						{ // Try using spec.
							Dwarf_Off Ref;
							Dwarf_Die pSpecDie;
							char const *pFuncName2;
							if (dwarf_attr(_pDie, DW_AT_specification, &pSpecAttr, &Error) == DW_DLV_OK && dwarf_global_formref(pSpecAttr, &Ref, &Error) == DW_DLV_OK)
							{
								if (dwarf_offdie(mp_pDwarf, Ref, &pSpecDie, &Error) == DW_DLV_OK)
								{
									if (dwarf_attrval_string(pSpecDie, DW_AT_name, &pFuncName2, &Error) == DW_DLV_OK)
										NewFunc.m_pName = pFuncName2;
									dwarf_dealloc(mp_pDwarf, pSpecDie, DW_DLA_DIE);
									pSpecDie = nullptr;
								}
							}
						}

						_Unit.m_SortedFunctions.f_Insert(std::move(NewFunc));
					}
					/* clang does not generate ranges for subprograms atm
					else if ( Tag == DW_TAG_subprogram)
					{
						Dwarf_Unsigned RangesPtr;
						if (dwarf_attrval_unsigned(_pDie, DW_AT_ranges, &RangesPtr, &Error) == DW_DLV_OK)
						{
							DMibTraceRaw("\tSub program has ranges\n");
						}
						else
						{
							DMibTraceRaw("\tSub program does not have ranges\n");
						}
					}
					//*/
				}

				int Ret;
				bool bRecurseRet = true;

				Dwarf_Die pRetDie;

				/* Search children. */
				Ret = dwarf_child(_pDie, &pRetDie, &Error);
				if (Ret == DW_DLV_ERROR)
				{
					mp_ErrorMessage = CSymStr::CFormat("fp_CollectFunctions: dwarf_child: {}") << dwarf_errmsg(Error);
					return false;
				}
				else if (Ret == DW_DLV_OK)
					bRecurseRet = fp_CollectFunctions(pRetDie, _Unit);

				if (!bRecurseRet)
					return false;

				return true;
			}

			// Always deallocated _pDie
			bool CSymbolsIndex::fp_CollectFunctions(Dwarf_Die _pDie, CUnit &_Unit) const
			{
				fp_CollectFunction(_pDie, _Unit);

				int Ret = DW_DLV_OK;
				bool bRecurseRet = true;

				Dwarf_Die pRetDie;

				// Check siblings
				Dwarf_Error Error;

				while (_pDie && Ret == DW_DLV_OK)
				{
					Ret = dwarf_siblingof(mp_pDwarf, _pDie, &pRetDie, &Error);

					dwarf_dealloc(mp_pDwarf, _pDie, DW_DLA_DIE);
					_pDie = nullptr;

					if (Ret == DW_DLV_ERROR)
					{
						mp_ErrorMessage = CSymStr::CFormat("fp_CollectFunctions: dwarf_siblingof: {}") << dwarf_errmsg(Error);
						return false;
					}
					else if (Ret == DW_DLV_OK)
					{
						_pDie = pRetDie;
						bRecurseRet = fp_CollectFunction(_pDie, _Unit);
					}
					else
					{
						// Is this possible? Is it an error?
						break;
					}

					if (!bRecurseRet)
						return false;
				}

				return true;
			}

			//
			// CSymbols
			//

			bool fg_FindModuleInfo(char const *_pFilename)
			{
				return false;
			}

			CSymbols::CSymbols()
			{
			}

			CSymbols::~CSymbols()
			{
			}

			CStackTraceInfo *CSymbols::f_AcquireStackTraceInfo(umint _Address)
			{
#if 1
				Dl_info Info;
				NMemory::fg_MemClear(Info);
				if (!dladdr((void *)_Address, &Info))
				{
					NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap> pTemp = fg_Construct(CSymStr("dladdr failed"), CSymStr(), CSymStr(), 0);
					return pTemp.f_Detach();
				}

				CSymStr FunctionName;
				if (Info.dli_sname)
				{
					int Status = -1;
					char *pDemangled = nullptr;
					pDemangled = abi::__cxa_demangle(Info.dli_sname, nullptr, nullptr, &Status);

					if (pDemangled && Status == 0)
					{
						FunctionName = (char const *)pDemangled;
#	ifdef _LIBCPP_BUILD_STATIC
						nontracked_free(pDemangled);
#	else
						free(pDemangled);
#	endif
					}
					else
						FunctionName = Info.dli_sname;
				}

				NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap> pTemp = fg_Construct
					(
						fg_Move(FunctionName)
						, CSymStr(Info.dli_fname ? Info.dli_fname : "")
						, CSymStr()
						, 0
					)
				;
				return pTemp.f_Detach();
#else
				DMibLock(mp_Lock);

				CSymStr ModuleFilename;
				umint ModuleBase = 0;

				// Find out which module the address is in (exe or shared lib)
				Dl_info Info;
				NMemory::fg_MemClear(Info);
				if (dladdr((void *)_Address, &Info))
				{
					ModuleFilename = Info.dli_fname;
					ModuleBase = reinterpret_cast<umint>(Info.dli_fbase);
					// DMibTrace("dladdr name: {}\n", (Info.dli_sname ? Info.dli_sname : ""));
				}
				else if (dladdr((void *)&fg_FindModuleInfo, &Info))
				{
					ModuleFilename = Info.dli_fname;
					ModuleBase = reinterpret_cast<umint>(Info.dli_fbase);
					NMemory::fg_MemClear(Info);
				}

				CSymbolsIndex *pIndex = nullptr;

				NStorage::TCUniquePointer<CSymbolsIndex, NMemory::CAllocator_NonTrackedHeap> *pStoredIndex = mp_IndexLookup.f_FindEqual(ModuleFilename);

				if (pStoredIndex)
					pIndex = (*pStoredIndex).f_Get();
				else
				{
					// DMibTrace("Creating index for {}\n", ModuleFilename);
					NStorage::TCUniquePointer<CSymbolsIndex, NMemory::CAllocator_NonTrackedHeap> pNewIndex = fg_Construct(ModuleFilename.f_GetStr(), ModuleBase);

					if (!pNewIndex->f_OK())
						pNewIndex.f_Clear();

					pIndex = pNewIndex.f_Get();

					mp_IndexLookup[ModuleFilename] = std::move(pNewIndex);
				}

				if (pIndex)
				{
					CLinuxStackTraceInfo *pInfo = pIndex->f_Lookup(_Address);

					if (pInfo && pInfo->m_FunctionName.f_IsEmpty() && Info.dli_sname != nullptr)
					{
						pInfo->m_FunctionName = Info.dli_sname;
						pInfo->m_pFunctionName = pInfo->m_FunctionName.f_GetStr();
					}

					if (!pInfo)
					{
						NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap> pTemp = fg_Construct
							(
								CSymStr(Info.dli_sname ? Info.dli_sname : "")
								, CSymStr(ModuleFilename)
								, CSymStr("")
								, 0
							)
						;
						pInfo = pTemp.f_Detach();
					}

					return pInfo;
				}
				else
				{
					CSymStr FunctionName = Info.dli_sname ? Info.dli_sname : "";
					CSymStr ModuleName = Info.dli_fname ? Info.dli_fname : "";
					CSymStr FileName = "<unknown>";
					int LineNumber = -1;

					NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap> pInfo = fg_Construct
						(
							std::move(FunctionName)
							, std::move(ModuleName)
							, std::move(FileName)
							, LineNumber
						)
					;

					return pInfo.f_Detach();
				}
#endif
			}

			void CSymbols::f_ReleaseStackTraceInfo(CStackTraceInfo *_pInfo)
			{
				DMibLock(mp_Lock);

				NStorage::TCUniquePointer<CLinuxStackTraceInfo, NMemory::CAllocator_NonTrackedHeap> pInfo = fg_Explicit((CLinuxStackTraceInfo *)_pInfo);
			}
		}
	}
}
