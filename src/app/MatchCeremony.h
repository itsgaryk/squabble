#pragma once
// The Ceremony_* scripts a match runs between its states.

namespace app::match {

void RunCeremony(const char* name);
// Starts `name` once the running ceremony is over.
void QueueCeremony(const char* name);
bool CeremonyRunning(float dt);

}  // namespace app::match
