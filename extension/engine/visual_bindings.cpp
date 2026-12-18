// SPDX-License-Identifier: GPL-3.0-only
#include "extension.h"

#if defined(__linux__) && defined(__i386__)
#include "engine/visual_bindings.h"
#include <IMemoryUtils.h>
#include <dlfcn.h>
#include <link.h>

namespace sourcetv::visual {
namespace {

struct Range {
	std::uintptr_t base;
	std::uintptr_t address;
	bool data;
	std::size_t available = 0;
};

int FindSegment(dl_phdr_info* module, std::size_t, void* context)
{
	auto& range = *static_cast<Range*>(context);
	if (module->dlpi_addr != range.base)
		return 0;
	const auto relative = range.address - range.base;
	for (int i = 0; i < module->dlpi_phnum; ++i) {
		const auto& ph = module->dlpi_phdr[i];
		if (ph.p_type != PT_LOAD || !(ph.p_flags & PF_R) ||
			!(ph.p_flags & (range.data ? PF_W : PF_X)) || relative < ph.p_vaddr)
			continue;
		const auto offset = relative - ph.p_vaddr;
		if (offset < ph.p_memsz) {
			range.available = ph.p_memsz - offset;
			break;
		}
	}
	return 1;
}

const char* Validate(Module module, Symbol symbol, void* address)
{
	Dl_info owner{};
	if (!dladdr(address, &owner) || !owner.dli_fname)
		return "module unavailable";
	const auto* slash = std::strrchr(owner.dli_fname, '/');
	const auto* expected = module == Module::Engine ? "engine_srv.so" : "server_srv.so";
	if (std::strcmp(slash ? slash + 1 : owner.dli_fname, expected))
		return "wrong module";
	IMemoryUtils* memory = nullptr;
	if (!SM_GET_LATE_IFACE(MEMORYUTILS, memory) || !memory)
		return "SourceMod memory utilities unavailable";
	void* handle = dlopen(owner.dli_fname, RTLD_NOLOAD | RTLD_NOW);
	if (!handle)
		return "loaded module unavailable";
	const bool matches = memory->ResolveSymbol(handle, symbol.name) == address;
	dlclose(handle);
	if (!matches)
		return "unexpected symbol";

	Range range{reinterpret_cast<std::uintptr_t>(owner.dli_fbase),
		reinterpret_cast<std::uintptr_t>(address), symbol.binding == Binding::Data};
	dl_iterate_phdr(FindSegment, &range);
	if (range.available < sizeof(void*))
		return "incompatible segment";
	const auto* bytes = static_cast<const unsigned char*>(address);
	if (symbol.binding == Binding::DetermineUpdate && !MatchesUpdate(bytes, range.available))
		return "incompatible update ABI";
	if (symbol.binding == Binding::SendSnapshot && !MatchesSend(bytes, range.available))
		return "incompatible frame layout";
	return nullptr;
}

} // namespace

void* Resolve(IGameConfig* config, Module module, Symbol symbol)
{
	void* address = nullptr;
	const char* reason = nullptr;
	if (!config->GetMemSig(symbol.key, &address))
		reason = "key missing";
	else if (!address)
		reason = "selector did not match";
	else
		reason = Validate(module, symbol, address);
	if (!reason)
		return address;
	META_CONPRINTF("[STVS] " GAMEDATA_FILE ".txt Signatures \"%s\" [linux, %s]: %s; %s disabled\n",
		symbol.key, module == Module::Engine ? "engine" : "server", reason,
		module == Module::Engine ? "survivor arms" : "muzzle light");
	return nullptr;
}

} // namespace sourcetv::visual
#endif
