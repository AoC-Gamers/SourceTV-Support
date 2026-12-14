// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#if defined(__linux__)
#include <sys/uio.h>
#include <unistd.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <vector>

namespace sourcetv::trace {
constexpr int batchSize = 32;
constexpr int nameSize = 256;

struct Sample {
	char bytes[nameSize];
	int length;

	void Finish(int available)
	{
		const auto* end = static_cast<const char*>(std::memchr(bytes, 0, available));
		length = end ? static_cast<int>(end - bytes) : (available == nameSize ? -2 : -1);
	}
};

// Restrict the copy to this process and SDK-provided names. Never run strlen,
// hashing or formatting on the pointer returned by the engine.
template <class Table>
bool ReadNames(Table& table, int first, int count, Sample* out)
{
	iovec sources[batchSize], dest[batchSize];
	for (int i = 0; i < count; ++i) {
		sources[i] = {const_cast<char*>(table.GetString(first + i)), nameSize};
		dest[i] = {out[i].bytes, nameSize};
	}
	int done = 0;
	while (done < count) {
		const int remain = count - done;
		auto bytes = process_vm_readv(getpid(), dest + done, remain, sources + done, remain, 0);
		if (bytes < 0) {
			if (errno == EINTR)
				continue;
			if (errno != EFAULT)
				return false;
			bytes = 0;
		}
		while (bytes >= nameSize) {
			out[done++].Finish(nameSize);
			bytes -= nameSize;
		}
		if (done < count) {
			// A short read may still contain the entire NUL-terminated name.
			out[done++].Finish(static_cast<int>(bytes));
		}
	}
	return true;
}

struct Counts {
	int failures = 0, firstFailure = -1;
	int truncated = 0, firstTruncated = -1;
	int different = 0, firstDifferent = -1;
	uint32_t digest = 2166136261u;

	void Observe(const Sample& s, int index)
	{
		if (s.length == -1 && failures++ == 0)
			firstFailure = index;
		if (s.length == -2 && truncated++ == 0)
			firstTruncated = index;
		for (int i = 0; i <= s.length; ++i)
			digest = (digest ^ static_cast<unsigned char>(s.bytes[i])) * 16777619u;
	}
};

// Keep only per-index fingerprints across map end. Neither names nor engine
// objects from the game server are needed when the old TV master is cleared.
struct Fingerprint {
	uint32_t digest;
	int length;

	explicit Fingerprint(const Sample& sample) : length(sample.length)
	{
		Counts one;
		one.Observe(sample, 0);
		digest = one.digest;
	}
};
using Baseline = std::vector<Fingerprint>;

template <class Table>
bool InspectMirror(Table& tv, int count, const Baseline& reference, Counts& result, Baseline* save = nullptr)
{
	Sample entries[batchSize];
	for (int i = 0; i < count; i += batchSize) {
		const int n = count - i < batchSize ? count - i : batchSize;
		if (!ReadNames(tv, i, n, entries))
			return false;
		for (int j = 0; j < n; ++j) {
			const int index = i + j;
			result.Observe(entries[j], index);
			if (save)
				save->emplace_back(entries[j]);
			if (static_cast<size_t>(index) >= reference.size())
				continue; // Changes in cardinality are reported independently.
			const Fingerprint current(entries[j]);
			const auto& old = reference[index];
			if (old.length != current.length || old.digest != current.digest) {
				if (result.different++ == 0)
					result.firstDifferent = index;
			}
		}
	}
	return true;
}

template <class Table>
bool Compare(Table& game, Table& tv, int start, int end, Counts& left, Counts& right, Baseline* save = nullptr)
{
	Sample a[batchSize], b[batchSize];
	for (int i = start; i < end; i += batchSize) {
		const int n = end - i < batchSize ? end - i : batchSize;
		if (!ReadNames(game, i, n, a) || !ReadNames(tv, i, n, b))
			return false;
		for (int j = 0; j < n; ++j) {
			left.Observe(a[j], i+j);
			right.Observe(b[j], i+j);
			if (save)
				save->emplace_back(b[j]);
			if (a[j].length < 0 || b[j].length < 0)
				continue;
			if (a[j].length != b[j].length || std::memcmp(a[j].bytes, b[j].bytes, a[j].length) != 0) {
				if (left.different++ == 0)
					left.firstDifferent = i+j;
			}
		}
	}
	return true;
}
} // namespace sourcetv::trace
#endif
