/*
	This file is part of D2DX.

	D2DX is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	D2DX is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with D2DX.  If not, see <https://www.gnu.org/licenses/>.
*/
#pragma once

#include <cstdint>
#include <string>

namespace d2dx
{
	/*
		Tells where another thread of the process is, to find out what a stalled thread waits for.
		The thread is only suspended while its registers and its stack are copied: nothing done
		meanwhile may take a lock that the thread could hold, such as the one of the heap.
	*/
	class StallSampler final
	{
	public:
		/* Where the thread is, then its callers: "module!export+0x0 < module+0x0 < ...". */
		static std::string Describe(
			_In_ HANDLE thread);

		/* Whether the bytes before a code address are a call, so the address can be a return address. */
		static bool FollowsCall(
			_In_reads_(length) const uint8_t* code,
			_In_ size_t length);
	};
}
