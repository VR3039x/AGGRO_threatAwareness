#pragma once

namespace RE { class Actor; }

namespace A99RO::Evidence {
    bool Start();
    void Reset(bool enabled);
    void Observe(RE::Actor* actor, RE::Actor* target, double* statsUs);
    void ClearTracks();
    void Flush();
}