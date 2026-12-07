// Copyright © Unbroken AB
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

namespace NMib::NDebug::NRemoteDebugger
{
	enum EChannel
	{
		EChannel_System
		, EChannel_Memory
	};

	enum EPacket
	{
		// System Channel
		EPacket_Sys_Initialize
		, EPacket_Sys_Disconnected

		, EPacket_Sys_ClientConnect // The client notifies the server of it's PID

		// Memory Channel
		, EPacket_Mem_AllocatorName
		, EPacket_Mem_AllocatorDelete
		, EPacket_Mem_ScopeEnter
		, EPacket_Mem_ScopeExit
		, EPacket_Mem_Alloc
		, EPacket_Mem_Resize
		, EPacket_Mem_Realloc
		, EPacket_Mem_Free
		, EPacket_Mem_GetSize
		, EPacket_Mem_Protect
		, EPacket_Mem_Commit
		, EPacket_Mem_Decommit
	};

	// TODO: Using Var-Ints for alot of these would probably save a load of bandwidth.

	// Special requirement for CPacketHeader: Size of in-mem struct == Size of serialised struct.
	struct CPacketHeader
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint8 m_Channel;
		uint8 m_Padding;
		uint16 m_PacketID;
		uint32 m_nBytes;
	};

	// Sys Packets

	struct CSysPacket_Initialize
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint32 m_Features;
	};

	struct CSysPacket_ClientConnect
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_PID;
	};

	// Mem Packets

	struct CMemPacket_AllocatorName
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		NStr::CStrNonTracked m_Name;
	};

	struct CMemPacket_AllocatorDelete
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
	};

	struct CMemPacket_ScopeEnter
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
	};

	struct CMemPacket_ScopeExit
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
	};

	struct CMemPacket_Alloc
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_Address;
		uint64 m_RequestedAlignment;
		uint64 m_RequestedSize;
		uint64 m_ReturnedSize;
		fp32 m_nBytesOverhead;
	};

	struct CMemPacket_Resize
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_OldAddress;
		uint64 m_Address;
		uint64 m_RequestedAlignment;
		uint64 m_RequestedSize;
		uint64 m_ReturnedSize;
		fp32 m_nBytesOverhead;
	};

	struct CMemPacket_Realloc
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_OldAddress;
		uint64 m_Address;
		uint64 m_RequestedAlignment;
		uint64 m_RequestedSize;
		uint64 m_ReturnedSize;
		fp32 m_nBytesOverhead;
	};

	struct CMemPacket_Free
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_Address;
	};

	struct CMemPacket_GetSize
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_Address;
		uint64 m_Size;
	};

	struct CMemPacket_Protect
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_Address;
		uint64 m_Size;
		uint64 m_Protect;
	};

	struct CMemPacket_Commit
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_Address;
		uint64 m_Size;
	};

	struct CMemPacket_Decommit
	{
		template <typename tf_CStream>
		void f_Read(tf_CStream &_Stream);

		template <typename tf_CStream>
		void f_Write(tf_CStream &_Stream) const;

		uint64 m_ThreadID;
		uint64 m_MemoryAllocator;
		uint64 m_Address;
		uint64 m_Size;
	};
}

#include "Malterlib_Debug_RemoteDebugger_Internal_Packets.hpp"
