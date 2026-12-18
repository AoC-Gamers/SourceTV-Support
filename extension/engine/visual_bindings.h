// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "visual_compatibility.h"

namespace sourcetv::visual {

enum class Binding { Function, Data, SendSnapshot, DetermineUpdate };
struct Symbol {
	const char* key;
	const char* name;
	Binding binding = Binding::Function;
};

enum class Module { Engine, Server };
void* Resolve(IGameConfig* config, Module module, Symbol symbol);

} // namespace sourcetv::visual
