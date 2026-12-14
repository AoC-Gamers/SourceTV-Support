// SPDX-License-Identifier: GPL-3.0-only
#if defined(__linux__)
#include "hooks/table_compare.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <sys/mman.h>
#include <vector>
#include <string>

struct Table {
	std::vector<const char*> values;
	const char* GetString(int i) const { return values.at(i); }
};

int main()
{
	using namespace sourcetv::trace;
	const int page = getpagesize();
	auto* memory = static_cast<char*>(mmap(nullptr, 2*page, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0));
	assert(memory != MAP_FAILED);
	assert(mprotect(memory+page, page, PROT_NONE) == 0);
	std::memcpy(memory+page-4, "end", 4);
	std::memset(memory, 'x', nameSize);
	std::vector<std::string> entries;
	for (int i=0; i<19107; ++i)
		entries.emplace_back("ambient/sound_" + std::to_string(i));
	Table a;
	for (const auto& entry : entries)
		a.values.push_back(entry.c_str());
	Table b = a;
	Counts left, right;
	const auto start = std::chrono::steady_clock::now();
	Baseline reference;
	assert(Compare(a,b,0,19107,left,right,&reference));
	Counts captured, intact;
	Baseline all;
	assert(InspectMirror(b,19107,{},captured,&all));
	assert(all.size()==reference.size() && captured.digest==right.digest);
	assert(InspectMirror(b,19107,reference,intact));
	assert(reference.size()==19107 && intact.digest==right.digest && !intact.different);
	const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start);
	assert(left.digest == right.digest && !left.different && !left.failures && !right.failures);
	b.values[11948] = "other";
	b.values[15020] = memory + page;
	b.values[15021] = memory + page - 4;
	a.values[15021] = "end";
	b.values[15022] = memory;
	b.values[15023] = nullptr;
	left = {};
	right = {};
	for (int i=0; i<19107; i+=768)
		assert(Compare(a,b,i,i+768 < 19107 ? i+768 : 19107,left,right));
	assert(left.different == 1 && left.firstDifferent == 11948);
	assert(right.failures == 2 && right.firstFailure == 15020);
	assert(right.truncated == 1 && right.firstTruncated == 15022);
	assert(!left.failures && !left.truncated);
	Counts finalNames;
	assert(InspectMirror(b,19107,all,finalNames));
	assert(finalNames.different==5 && finalNames.firstDifferent==11948);
	assert(finalNames.failures==2 && finalNames.firstFailure==15020);
	assert(finalNames.truncated==1 && finalNames.firstTruncated==15022);
	Counts shorter;
	assert(InspectMirror(b,11948,reference,shorter) && !shorter.different);
	Counts noReference;
	assert(InspectMirror(b,19107,{},noReference) && noReference.failures==2);
	assert(munmap(memory, 2*page) == 0);
	std::printf("table_compare: 19107 names per side, %lld us, mismatch and unreadable names detected\n", static_cast<long long>(us.count()));
}
#else
int main() {}
#endif
