#pragma once

namespace RE { class Actor; }

namespace A99RO::Evidence {
    void Start();
    void Reset(bool enabled);
    void Observe(RE::Actor* actor, RE::Actor* target);
    void ClearTracks();
    void Flush();
}