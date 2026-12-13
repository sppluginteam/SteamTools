/**
 * =============================================================================
 * SteamTools - lightweight virtual function hooking for Steamworks interfaces.
 * Copyright (C) 2010 Asher Baker (asherkin).  All rights reserved.
 * Copyright (C) 2024 SteamTools contributors.  All rights reserved.
 * =============================================================================
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License, version 3.0, as published by the
 * Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * As a special exception, AlliedModders LLC gives you permission to link the
 * code of this program (as well as its derivative works) to "Half-Life 2," the
 * "Source Engine," the "SourcePawn JIT," and any Game MODs that run on software
 * by the Valve Corporation.  You must obey the GNU General Public License in
 * all respects for all other code used.  Additionally, AlliedModders LLC grants
 * this exception to all derivative works.  AlliedModders LLC defines further
 * exceptions, found in LICENSE.txt (as of this writing, version JULY-31-2007),
 * or <http://www.sourcemod.net/license.php>.
 * =============================================================================
 */

/**
 * @file vtablehook.h
 * @brief Hooks virtual functions of Steamworks interfaces.
 *
 * The extension used to rely on Metamod:Source's SourceHook for this, which
 * tied it to Metamod:Source 1.x (SourceHook was replaced by KHook in
 * Metamod:Source 2.0) and left the hook pointer uninitialised when SourceMod
 * loaded the extension.  The helper below is completely self contained: it
 * locates the vtable slot of a virtual member function and swaps the entry in
 * place, restoring it when the hook is removed.
 *
 * The slot address is derived from the member function pointer itself:
 *  * On the Itanium C++ ABI (gcc/clang) a pointer to a virtual member function
 *    stores "vtable index + 1" in its first word.
 *  * On MSVC the pointer references a small thunk that loads the vtable out of
 *    "this" and jumps through the slot; the slot offset is encoded in it.
 *
 * Both approaches are the same ones SourceHook uses internally.
 */

#ifndef _INCLUDE_STEAMTOOLS_VTABLEHOOK_H_
#define _INCLUDE_STEAMTOOLS_VTABLEHOOK_H_

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#include <sys/mman.h>
#endif

/**
 * Member functions use a different calling convention than free functions on
 * 32-bit Windows (__thiscall), so the replacement functions have to use it as
 * well.  Every other platform passes "this" as the first argument, which is
 * exactly what a free function taking the interface pointer does.
 */
#if defined(_MSC_VER) && !defined(_M_X64) && !defined(_M_AMD64)
#define STEAMTOOLS_THISCALL __thiscall
#else
#define STEAMTOOLS_THISCALL
#endif

namespace SteamToolsHooks
{

/**
 * @brief Extracts the vtable offset from an MSVC virtual call thunk.
 *
 * MSVC emits a tiny thunk for every virtual member function:
 *
 *   mov eax, [ecx]           ; 8B 01         (x86)
 *   jmp dword ptr [eax+4]    ; FF 60 04      (x86, 8 bit displacement)
 *
 *   mov rax, [rcx]           ; 48 8B 01      (x64)
 *   jmp qword ptr [rax+318h] ; FF A0 18 03 00 00
 *
 * Variadic functions use the "this" pointer as their first stack argument
 * instead, which yields a slightly different prologue.
 *
 * @param mfp		The address of the thunk.
 * @return			The vtable slot offset in bytes, or -1 on failure.
 */
inline int GetMSVTVTableOffset(void *mfp)
{
	unsigned char *addr = static_cast<unsigned char *>(mfp);
	if (addr == NULL)
		return -1;

	/* The thunk may be a plain jump to the real thunk. */
	if (addr[0] == 0xE9)
	{
		int32_t rel = 0;
		memcpy(&rel, addr + 1, sizeof(rel));
		addr += 5 + rel;
	}

	bool ok = false;
	if (addr[0] == 0x8B && addr[1] == 0x44 && addr[2] == 0x24 && addr[3] == 0x04 &&
	    addr[4] == 0x8B && addr[5] == 0x00)
	{
		addr += 6;                            /* mov eax, [esp+4]; mov eax, [eax] */
		ok = true;
	}
	else if (addr[0] == 0x8B && addr[1] == 0x01)
	{
		addr += 2;                            /* mov eax, [ecx] */
		ok = true;
	}
	else if (addr[0] == 0x48 && addr[1] == 0x8B && addr[2] == 0x01)
	{
		addr += 3;                            /* mov rax, [rcx] */
		ok = true;
	}

	if (!ok)
		return -1;

	if (*addr++ != 0xFF)
		return -1;

	if (*addr == 0x60)                        /* jmp [eax+disp8] */
	{
		return static_cast<int>(*++addr) / static_cast<int>(sizeof(void *));
	}
	else if (*addr == 0xA0)                   /* jmp [eax+disp32] */
	{
		int32_t disp = 0;
		memcpy(&disp, addr + 1, sizeof(disp));
		return static_cast<int>(disp) / static_cast<int>(sizeof(void *));
	}
	else if (*addr == 0x20)                   /* jmp [eax] */
	{
		return 0;
	}

	return -1;
}

/**
 * @brief Returns the vtable index of a virtual member function.
 *
 * @tparam	RetType	The return type of the method.
 * @tparam	Iface	The class declaring the method.
 * @tparam	Params	The parameter types of the method.
 * @param		mfp		A pointer to the virtual member function.
 * @return			The zero based index of the function, or -1 if the
 *					function is not virtual or the layout is unsupported.
 */
template <typename RetType, typename Iface, typename... Params>
inline int GetVTableIndex(RetType (Iface::*mfp)(Params...))
{
#if defined(_MSC_VER)
	/* The first word of the member function pointer is the code address. */
	void *pCode = NULL;
	memcpy(&pCode, &mfp, sizeof(void *));
	return GetMSVTVTableOffset(pCode);
#elif defined(__GNUC__)
	/* Itanium C++ ABI: for a virtual function the first word holds
	 * "vtable index + 1"; the low bit is always set for virtual functions. */
	union
	{
		void *funcadr;
		intptr_t vtable_index_plus1;
	} bits;

	memset(&bits, 0, sizeof(bits));
	memcpy(&bits, &mfp, sizeof(bits));

	if ((bits.vtable_index_plus1 & 1) == 0)
		return -1;

	return static_cast<int>((bits.vtable_index_plus1 - 1) / static_cast<int>(sizeof(void *)));
#else
	(void)mfp;
	return -1;
#endif
}

/**
 * @brief Replaces a single entry of a vtable and restores it on demand.
 */
class CVTableHook
{
public:
	CVTableHook() : m_pSlot(NULL), m_pOriginal(NULL)
	{
	}

	~CVTableHook()
	{
		Unhook();
	}

	/**
	 * @brief Installs the hook.
	 *
	 * @param pObject		An instance of the interface that declares the
	 *						method to hook.
	 * @param index		The vtable index of the method.
	 * @param pReplacement	Address of the replacement function.
	 * @return				True on success, false on failure.
	 */
	bool Hook(void *pObject, int index, void *pReplacement)
	{
		if (m_pSlot != NULL || pObject == NULL || pReplacement == NULL || index < 0)
			return false;

		void **pVTable = *reinterpret_cast<void ***>(pObject);
		if (pVTable == NULL)
			return false;

		void **pSlot = &pVTable[index];
		void *pOriginal = *pSlot;
		if (pOriginal == NULL)
			return false;

		if (!WriteSlot(pSlot, pReplacement))
			return false;

		m_pSlot = pSlot;
		m_pOriginal = pOriginal;
		return true;
	}

	/**
	 * @brief Removes the hook and restores the original vtable entry.
	 */
	void Unhook()
	{
		if (m_pSlot == NULL)
			return;

		WriteSlot(m_pSlot, m_pOriginal);

		m_pSlot = NULL;
		m_pOriginal = NULL;
	}

	/**
	 * @brief Returns the address of the original function.
	 */
	void *GetOriginalFunction() const
	{
		return m_pOriginal;
	}

	/**
	 * @brief Returns whether the hook is currently installed.
	 */
	bool IsHooked() const
	{
		return m_pSlot != NULL;
	}

private:
	/**
	 * @brief Writes a vtable slot, temporarily making the page writable.
	 */
	static bool WriteSlot(void **pSlot, void *pValue)
	{
#if defined(_WIN32)
		SYSTEM_INFO si;
		GetSystemInfo(&si);

		uintptr_t page = reinterpret_cast<uintptr_t>(pSlot);
		page &= ~static_cast<uintptr_t>(si.dwPageSize - 1);

		DWORD oldProtect = 0;
		if (!VirtualProtect(reinterpret_cast<void *>(page), si.dwPageSize, PAGE_READWRITE, &oldProtect))
			return false;

		*pSlot = pValue;

		VirtualProtect(reinterpret_cast<void *>(page), si.dwPageSize, oldProtect, NULL);
		return true;
#else
		long pageSize = sysconf(_SC_PAGESIZE);
		if (pageSize <= 0)
			pageSize = 4096;

		uintptr_t page = reinterpret_cast<uintptr_t>(pSlot);
		page &= ~static_cast<uintptr_t>(pageSize - 1);

		int oldProtect = GetPageProtection(reinterpret_cast<void *>(page));

		if (mprotect(reinterpret_cast<void *>(page), static_cast<size_t>(pageSize), PROT_READ | PROT_WRITE) != 0)
			return false;

		*pSlot = pValue;

		if (oldProtect >= 0)
			mprotect(reinterpret_cast<void *>(page), static_cast<size_t>(pageSize), oldProtect);

		return true;
#endif
	}

#if !defined(_WIN32)
	/**
	 * @brief Looks up the current protection bits of a page.
	 *
	 * The vtable usually lives in a read only (and sometimes executable)
	 * section, so the original protection has to be restored afterwards.
	 */
	static int GetPageProtection(void *pAddress)
	{
		FILE *fp = fopen("/proc/self/maps", "r");
		if (fp == NULL)
			return -1;

		uintptr_t address = reinterpret_cast<uintptr_t>(pAddress);
		int prot = -1;
		char line[512];

		while (fgets(line, sizeof(line), fp) != NULL)
		{
			unsigned long start = 0;
			unsigned long end = 0;
			char perms[8] = {0};

			if (sscanf(line, "%lx-%lx %7s", &start, &end, perms) != 3)
				continue;

			if (address < static_cast<uintptr_t>(start) || address >= static_cast<uintptr_t>(end))
				continue;

			prot = 0;
			if (perms[0] == 'r')
				prot |= PROT_READ;
			if (perms[1] == 'w')
				prot |= PROT_WRITE;
			if (perms[2] == 'x')
				prot |= PROT_EXEC;

			break;
		}

		fclose(fp);
		return prot;
	}
#endif

private:
	void **m_pSlot;
	void *m_pOriginal;
};

}

#endif // _INCLUDE_STEAMTOOLS_VTABLEHOOK_H_
