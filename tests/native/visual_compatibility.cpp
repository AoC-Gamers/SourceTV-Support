// SPDX-License-Identifier: GPL-3.0-only
#include "engine/visual_compatibility.h"

#include <array>
#include <cassert>
#include <climits>
#include <cstdio>
#include <initializer_list>

using namespace sourcetv::visual;

namespace {
template<std::size_t N>
void Put(std::array<unsigned char, N>& bytes, std::size_t offset, std::initializer_list<unsigned char> data)
{
	assert(offset <= N && data.size() <= N - offset);
	for (auto byte : data)
		bytes[offset++] = byte;
}
} // namespace

int main()
{
	assert(ValidHandleOffset(0, 128));
	assert(ValidHandleOffset(128, 0));
	assert(ValidHandleOffset(128, 4));
	assert(!ValidHandleOffset(0, 0));
	assert(!ValidHandleOffset(128, -4));
	assert(!ValidHandleOffset(0, 3));
	assert(!ValidHandleOffset(UINT_MAX, 1));
	assert(!ValidHandleOffset(INT_MAX - 3, 4));
	assert(!ValidHandleOffset(8, INT_MAX));

	// Independent Linux i386 examples of the instructions used by the serializer.
	std::array<unsigned char, 399> update{};
	Put(update, 6, {0x89, 0xc3});
	Put(update, 14, {0x8b, 0x40, 24, 0x3b, 0x43, 20});
	Put(update, 54, {0x8b, 0x93, 60, 1, 0, 0});
	Put(update, 74, {0x8b, 0xb3, 64, 1, 0, 0});
	Put(update, 128, {0x8b, 0x53, 56, 0x39, 0x53, 52});
	Put(update, 189, {0x8b, 0x52, 4});
	Put(update, 382, {0x8b, 0x43, 52, 0x8b, 0x50, 40});
	Put(update, 396, {0x8b, 0x70, 36});
	assert(MatchesUpdate(update.data(), update.size()));
	assert(!MatchesUpdate(nullptr, update.size()));
	assert(!MatchesUpdate(update.data(), update.size() - 1));
	for (int index : {7, 16, 19, 56, 77, 130, 133, 191, 384, 387, 398}) {
		update[index] ^= 1;
		assert(!MatchesUpdate(update.data(), update.size()));
		update[index] ^= 1;
	}
	update[100] ^= 1;
	assert(MatchesUpdate(update.data(), update.size()));

	std::array<unsigned char, 273> send{};
	Put(send, 267, {0x39, 0x87, 24, 1, 0, 0});
	assert(MatchesSend(send.data(), send.size()));
	assert(!MatchesSend(nullptr, send.size()));
	assert(!MatchesSend(send.data(), send.size() - 1));
	send[269] ^= 4;
	assert(!MatchesSend(send.data(), send.size()));
	std::puts("visual_compatibility: update ABI, frame layout and handle offsets validated");
}
