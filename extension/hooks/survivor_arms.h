// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class CClientFrame;
class CHLTVServer;

namespace sourcetv::arms {

void Start();
void Stop();
void ClearFrames();
void Capture(CHLTVServer* server, CClientFrame* frame);

} // namespace sourcetv::arms
