// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace sourcetv::visual {

// Linux i386 layout shared by the checks and the viewmodel serializer.
constexpr int PackData = 36;
constexpr int PackBits = 40;
constexpr int PackChangeList = 44;
constexpr int SnapshotTick = 4;
constexpr int FrameSnapshot = 280;
constexpr int FromIndex = 20;
constexpr int ToIndex = 24;
constexpr int FromPack = 52;
constexpr int ToPack = 56;
constexpr int FromSnapshot = 316;
constexpr int ToSnapshot = 320;

inline bool ValidHandleOffset(unsigned base, int slot)
{
	// A nested table may have a zero base and store the full offset on slot 0.
	constexpr unsigned limit = std::numeric_limits<int>::max() - sizeof(std::uint32_t);
	return slot >= 0 && base <= limit && static_cast<unsigned>(slot) <= limit - base &&
		base + slot > 0 && (base + slot) % alignof(std::uint32_t) == 0;
}

// This local function has a compiler-specific calling convention. Its symbol
// alone cannot establish the register or the layout used by Determine().
constexpr std::size_t UpdateBytes = 0x18f;
inline bool MatchesUpdate(const unsigned char* code, std::size_t bytes)
{
	constexpr unsigned char argument[] = {0x89, 0xc3}; // info in EAX, retained in EBX
	constexpr unsigned char indices[] = {0x8b, 0x40, ToIndex, 0x3b, 0x43, FromIndex};
	constexpr unsigned char previous[] = {0x8b, 0x93, FromSnapshot & 255, FromSnapshot >> 8, 0, 0};
	constexpr unsigned char current[] = {0x8b, 0xb3, ToSnapshot & 255, ToSnapshot >> 8, 0, 0};
	constexpr unsigned char packs[] = {0x8b, 0x53, ToPack, 0x39, 0x53, FromPack};
	constexpr unsigned char tick[] = {0x8b, 0x52, SnapshotTick};
	constexpr unsigned char bits[] = {0x8b, 0x43, FromPack, 0x8b, 0x50, PackBits};
	constexpr unsigned char data[] = {0x8b, 0x70, PackData};
	static_assert(UpdateBytes == 0x18c + sizeof(data));
	return code && bytes >= UpdateBytes &&
		!std::memcmp(code + 6, argument, sizeof(argument)) &&
		!std::memcmp(code + 0xe, indices, sizeof(indices)) &&
		!std::memcmp(code + 0x36, previous, sizeof(previous)) &&
		!std::memcmp(code + 0x4a, current, sizeof(current)) &&
		!std::memcmp(code + 0x80, packs, sizeof(packs)) &&
		!std::memcmp(code + 0xbd, tick, sizeof(tick)) &&
		!std::memcmp(code + 0x17e, bits, sizeof(bits)) &&
		!std::memcmp(code + 0x18c, data, sizeof(data));
}

constexpr std::size_t SendBytes = 0x111;
inline bool MatchesSend(const unsigned char* code, std::size_t bytes)
{
	constexpr unsigned char snapshot[] = {0x39, 0x87, FrameSnapshot & 255, FrameSnapshot >> 8, 0, 0};
	static_assert(SendBytes == 0x10b + sizeof(snapshot));
	return code && bytes >= SendBytes && !std::memcmp(code + 0x10b, snapshot, sizeof(snapshot));
}

} // namespace sourcetv::visual
