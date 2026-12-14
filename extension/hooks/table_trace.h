// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace sourcetv::trace {
bool Enabled();
void MasterReady();
void Snapshot(const char* phase);
void Frame();
void End();
void Shutdown();
} // namespace sourcetv::trace
