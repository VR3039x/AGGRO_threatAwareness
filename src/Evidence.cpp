#include "PCH.h"
#include "Evidence.h"
#include <chrono>
// ersh1/Precision 9ef45e0d8d9e3cf8b2df444f05142c1e7bf41cd4, unmodified modder API.
// https://github.com/ersh1/Precision (COPYING, EXCEPTIONS; GPLv3 text in include/FLICK/LICENSE.md)
#pragma push_macro("GetModuleHandle")
#undef GetModuleHandle
#define GetModuleHandle GetModuleHandleA
#include <PrecisionAPI.h>
#pragma pop_macro("GetModuleHandle")

namespace A99RO::Evidence {
    namespace {
        using ID = RE::FormID;
        struct Hit {
            uint64_t ms;
            ID attacker, victim;
            float total, physical, blocked, resistedPhysical, resistedTyped;
            ID observedTarget;
            bool populated;
        };
        struct Stats { float hp, maxHP, threat; };
        struct Sample {
            uint64_t ms;
            ID actor, previous, target;
            Stats self, focus;
        };
        struct Batch {
            std::array<Hit,256> hits;
            std::array<Sample,256> samples;
            size_t hitCount{}, sampleCount{}, droppedHits{}, droppedSamples{};
        };
        struct Track {
            ID actor{}, target{};
            uint64_t seen{}, sampled{};
            bool hit{};
            constexpr bool Due(ID next, uint64_t now) const {
                return hit || next != target || now - sampled >= 2000;
            }
        };
        static_assert(Track{1,2,100,100}.Due(3,100) && !Track{1,2,100,100}.Due(2,101));

        std::mutex lock;
        bool enabled{};
        uint64_t generation{};
        std::string_view precision = "unavailable";
        std::array<Track,128> tracks;
        Batch buffers[2];
        unsigned active{};

        // Precision owns both references. Copy only IDs and scalars, including same-tick contacts.
        void PostHit(const PRECISION_API::PrecisionHitData& contact, const RE::HitData& data)
        {
            std::scoped_lock guard(lock);
            if (!enabled || !contact.attacker || !contact.target) return;
            Hit h{GetTickCount64(), contact.attacker->GetFormID(), contact.target->GetFormID()};
            for (auto& t : tracks) {
                if (!t.actor) break;  // Observe fills the first empty slot; resets clear the whole array.
                if (t.actor == h.victim && h.ms - t.seen <= 100) {
                    h.observedTarget = t.target;
                    t.hit = true;  // Refresh HP on the next observation, not in the callback.
                    break;
                }
            }
            if (!h.observedTarget) return;
            auto& b = buffers[active];
            if (b.hitCount == b.hits.size()) {
                ++b.droppedHits;
                return;
            }
            // PendingHit.cpp can skip HitData_Populate if the attacker has no process.
            if (data.aggressor && data.target) {
                h.populated = true;
                h.total = data.totalDamage;
                h.physical = data.physicalDamage;
                h.blocked = data.percentBlocked;
                h.resistedPhysical = data.resistedPhysicalDamage;
                h.resistedTyped = data.resistedTypedDamage;
            }
            b.hits[b.hitCount++] = h;
        }

        Stats ReadStats(RE::Actor* actor)
        {
            constexpr auto health = RE::ActorValue::kHealth;
            // Multi-runtime Actor's compile-time base offset differs from the live actor layout.
            Stats out{actor->AsActorValueOwner()->GetActorValue(health), actor->GetActorValueMax(health), NAN};
            if (auto* group = actor->GetCombatGroup()) {
                const auto handle = actor->GetHandle();
                RE::BSReadLockGuard guard(group->lock);
                for (const auto& member : group->members) {
                    if (member.memberHandle == handle) {
                        out.threat = member.threatValue;
                        break;
                    }
                }
            }
            return out;
        }
    }

    bool Start()
    {
        using namespace PRECISION_API;
        if (!GetModuleHandleW(L"Precision.dll")) return false;
        auto* api = static_cast<IVPrecision1*>(RequestPluginAPI(InterfaceVersion::V1));
        if (api) precision = api->AddPostHitCallback(SKSE::GetPluginHandle(), PostHit) == APIResult::OK ?
            "post-hit V1" : "registration failed";
        return precision == "post-hit V1";
    }

    void Reset(bool on)
    {
        std::scoped_lock guard(lock);
        enabled = on;
        ++generation;
        tracks.fill({});
        auto& b = buffers[active];
        b.hitCount = b.sampleCount = b.droppedHits = b.droppedSamples = 0;
    }


    void ClearTracks()
    {
        std::scoped_lock guard(lock);
        tracks.fill({});
    }

    void Observe(RE::Actor* actor, RE::Actor* target, double* statsUs)
    {
        if (!actor || !target) return;
        const auto now = GetTickCount64();
        const ID id = actor->GetFormID(), next = target->GetFormID();
        std::unique_lock guard(lock);
        if (!enabled) return;
        auto* slot = &tracks.front();
        for (auto& t : tracks) {
            if (!t.actor || t.actor == id) {
                slot = &t;
                break;
            }
            if (t.seen < slot->seen) slot = &t;
        }
        // Don't infer a switch across a gap in hostile-candidate visibility.
        if (slot->actor != id || now - slot->seen > 2000) *slot = {id};
        slot->seen = now;
        if (!slot->Due(next,now)) return;
        auto& b = buffers[active];
        if (b.sampleCount == b.samples.size()) {
            ++b.droppedSamples;
            return;
        }
        const auto epoch = generation;
        const ID previous = slot->target;
        slot->target = next;
        slot->sampled = now;
        slot->hit = false;
        // Never nest an engine lock under the evidence/settings locks.
        guard.unlock();
        using Clock = std::chrono::steady_clock;
        const auto began = statsUs ? Clock::now() : Clock::time_point{};
        Sample sample{now,id,previous,next,ReadStats(actor),ReadStats(target)};
        if (statsUs) *statsUs = std::chrono::duration<double,std::micro>(Clock::now()-began).count();
        guard.lock();
        if (epoch == generation) b.samples[b.sampleCount++] = sample;
    }

    void Flush()
    {
        std::unique_lock guard(lock);
        auto& b = buffers[active];
        if (!enabled || (!b.hitCount && !b.sampleCount)) return;
        active ^= 1;
        const auto epoch = generation;
        guard.unlock();

        std::string text;
        text.reserve(128 + 192*b.sampleCount + 224*b.hitCount);
        auto out = std::back_inserter(text);
        std::format_to(out,"Evidence epoch={} Precision={} hits={} samples={} droppedHits={} droppedSamples={}",
            epoch,precision,b.hitCount,b.sampleCount,b.droppedHits,b.droppedSamples);
        for (const auto& h : std::span(b.hits).first(b.hitCount)) {
            std::format_to(out,"\nms={} Precision attacker={:08X} victim={:08X} victimLastTarget={:08X}",
                h.ms,h.attacker,h.victim,h.observedTarget);
            if (h.populated)
                std::format_to(out," totalDamage={} physicalDamage={} percentBlocked={} resistedPhysical={} resistedTyped={}",
                    h.total,h.physical,h.blocked,h.resistedPhysical,h.resistedTyped);
            else text += " HitData=unknown";
        }
        for (const auto& s : std::span(b.samples).first(b.sampleCount)) {
            std::format_to(out,"\nms={} {} actor={:08X} hp={}/{} threatValue={} previous={:08X} target={:08X} targetHP={}/{} targetThreatValue={}",
                s.ms,!s.previous ? "initial" : s.previous == s.target ? "sample" : "switch",s.actor,
                s.self.hp,s.self.maxHP,s.self.threat,s.previous,s.target,s.focus.hp,s.focus.maxHP,s.focus.threat);
        }
        b.hitCount = b.sampleCount = b.droppedHits = b.droppedSamples = 0;
        SKSE::log::info("{}",text);
    }
}