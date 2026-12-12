// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace RE
{
	class Actor;
}

// A testing aid for armor 3D left on an actor after the armor came off ([Debug] DumpBiped,
// docs/DEVELOPMENT.md): logs which armor each biped slot holds and every skinned shape under the
// actor's third-person 3D with its body-part partitions. Reads only.
namespace BipedDump
{
	// Logs the actor's biped slots and skinned shapes under the given heading, when [Debug]
	// DumpBiped is on; does nothing otherwise. Contract: game thread.
	void Log(RE::Actor& a_actor, std::string_view a_when);
}
