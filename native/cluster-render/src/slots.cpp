/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Robert Nisipeanu
 * Modified 2026-12-13 by DrStranger: the HUD slot probe (PROTOCOL.md "Probing the HUD's slots").
 * Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: the probe of another scene in hud's own slot
 * waits while that slot still lists hud's own scene, leaving, instead of ending as if it showed stock content. */
#include "slots.h"

#include <algorithm>
#include <cstdio>

#include "log.h"

namespace crs {

namespace {

/* Retries of a contending target, and after a refusal or no answer. */
const int64_t kLadder[] = {2000, 5000, 10000, 20000, 30000};
const int kLadderSteps = sizeof kLadder / sizeof kLadder[0];

/* HmiMain3D publishes its cluster and HUD scenes with ids 0x0100xxxx. */
bool stock_scene(uint64_t id) { return (id >> 16) == 0x0100; }

std::string parked_reason(Holder h)
{
    return h == Holder::None ? std::string("parked") : std::string("parked behind ") + holder_name(h);
}

/* A stalled fetch at kStartTimeoutMs, for its INCIDENT line. */
std::string stall_text(bool accepted)
{
    return std::string(accepted ? "fetch accepted but never completed"
                                : "no answer after a stalled fetch") +
           " in " + std::to_string((long long)SlotManager::kStartTimeoutMs) + " ms";
}

}  // namespace

const int64_t SlotManager::kTakeOverMs[6] = {1500, 1500, 1500, 1500, 10000, 30000};
static const int kTakeOverSteps = sizeof SlotManager::kTakeOverMs / sizeof SlotManager::kTakeOverMs[0];

const char *holder_name(Holder h)
{
    switch (h) {
    case Holder::Us: return "us";
    case Holder::Stock: return "stock";
    case Holder::Foreign: return "foreign";
    default: return "none";
    }
}

const char *rendering_name(Rendering r)
{
    switch (r) {
    case Rendering::Checking: return "checking";
    case Rendering::Verified: return "verified";
    case Rendering::Unobservable: return "unobservable";
    default: return "none";
    }
}

const char *target_state_name(TargetState s)
{
    switch (s) {
    case TargetState::Acquiring: return "acquiring";
    case TargetState::Parked: return "parked";
    case TargetState::Shown: return "shown";
    case TargetState::Lingering: return "lingering";
    case TargetState::Waiting: return "waiting";
    case TargetState::Unavailable: return "unavailable";
    case TargetState::Loading: return "loading";
    case TargetState::Loaded: return "loaded";
    default: return "idle";
    }
}

SlotManager::SlotManager(Port *port, Scenes *scenes) : port_(port), scenes_(scenes)
{
}

void SlotManager::add(const TargetSpec &t)
{
    specs_.push_back(t);
    t_.push_back(Target());
}

int SlotManager::index(const std::string &name) const
{
    for (size_t i = 0; i < specs_.size(); i++)
        if (specs_[i].name == name)
            return (int)i;
    return -1;
}

int SlotManager::by_scene(uint64_t scene_id) const
{
    /* A scene id belongs to at most one requested or loaded target
     * (scene_busy). */
    for (size_t i = 0; i < specs_.size(); i++)
        if (specs_[i].scene_id == scene_id && (t_[i].requested || t_[i].loaded))
            return (int)i;
    return -1;
}

int SlotManager::by_held(uint64_t scene_id) const
{
    for (size_t i = 0; i < specs_.size(); i++)
        if (specs_[i].scene_id == scene_id && (t_[i].requested || t_[i].kept || (t_[i].loaded && t_[i].unmapping)))
            return (int)i;
    return -1;
}

int SlotManager::by_published(uint64_t scene_id) const
{
    /* and to at most one published target (acquire) */
    for (size_t i = 0; i < specs_.size(); i++)
        if (specs_[i].scene_id == scene_id && t_[i].scene)
            return (int)i;
    return -1;
}

bool SlotManager::scene_busy(int i) const
{
    for (size_t j = 0; j < specs_.size(); j++)
        if ((int)j != i && specs_[j].scene_id == specs_[i].scene_id && (t_[j].requested || t_[j].kept || t_[j].loaded))
            return true;
    return false;
}

bool SlotManager::scene_wanted(int i) const
{
    for (size_t j = 0; j < specs_.size(); j++)
        if ((int)j != i && specs_[j].scene_id == specs_[i].scene_id && t_[j].wanted)
            return true;
    return false;
}

void SlotManager::give_way(int i, int64_t now_ms)
{
    for (size_t k = 0; k < specs_.size(); k++) {
        const int j = (int)k;
        if (j == i || specs_[j].scene_id != specs_[i].scene_id || !t_[j].loaded || t_[j].wanted)
            continue;
        log_info("target %s: its loaded scene 0x%llx released for target %s, which shares its scene id",
                 specs_[j].name.c_str(), (unsigned long long)specs_[j].scene_id, specs_[i].name.c_str());
        take_down(j, now_ms);
        set(j, TargetState::Waiting, Holder::None, "scene id in use by another target", now_ms, now_ms);
    }
}

int SlotManager::slot_status(uint64_t id) const
{
    auto it = slots_.find(id);
    return it == slots_.end() || it->second.empty() ? -1 : (int)it->second.front().status;
}

const SlotInfo *SlotManager::holder_row(int i) const
{
    auto it = slots_.find(specs_[i].slot);
    if (it == slots_.end())
        return nullptr;
    for (const SlotInfo &s : it->second)
        if ((s.map_status == 1 || s.map_status == 2) && s.content && holder_of(s.content, s.slot) != Holder::Us)
            return &s;
    return nullptr;
}

bool SlotManager::named(int i) const
{
    auto it = slots_.find(specs_[i].slot);
    if (it == slots_.end())
        return false;
    for (const SlotInfo &s : it->second)
        if ((s.map_status == 1 || s.map_status == 2) && s.content == specs_[i].scene_id)
            return true;
    return false;
}

Holder SlotManager::holder_of(uint64_t content, uint64_t slot) const
{
    if (content == 0)
        return Holder::None;
    const int i = by_held(content);
    if (i >= 0 && specs_[i].slot == slot)
        return Holder::Us;
    return stock_scene(content) ? Holder::Stock : Holder::Foreign;
}

Holder SlotManager::other_holder(int i) const
{
    const SlotInfo *s = holder_row(i);
    return s ? holder_of(s->content, s->slot) : Holder::None;
}

static const char kPopupReason[] = "a stock pop-up shows in its place";

/* The HMI's route guidance (HmiMain3D's roadbook scenes,
 * CRbIcRemoteActivityBase::getSceneID): on the HUD 0x01000200, 0x01000201,
 * 0x01000210 (BMW's guidance) and 0x01000211; on the cluster 0x01000300,
 * 0x01000301 and 0x01000310-0x01000314 (0x01000310: the turn box). No
 * target gives way to them in its yield slots. The HMI's assisted driving
 * view (0x01000360, Kombi_SichtAbsichtScene, in 0x111) is not guidance. */
static bool is_guidance(uint64_t content)
{
    switch (content) {
    case 0x01000200: case 0x01000201: case 0x01000210: case 0x01000211:
    case 0x01000300: case 0x01000301: case 0x01000310: case 0x01000311:
    case 0x01000312: case 0x01000313: case 0x01000314:
        return true;
    default:
        return false;
    }
}

bool SlotManager::popup_blocks(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (!t.yield) {
        if (t.popup_ms >= 0)
            log_info("target %s: a layer keeps it shown (yield 0); asking again", spec.name.c_str());
        t.popup_ms = -1;
        return false;
    }
    bool shown = false;
    /* Stock content parked behind ours in our own slot (the HMI mapped its
     * content after ours: Google Maps' turn cards on the HUD) - a target
     * that doesn't contend gives way to it, or the HMI moves that content
     * elsewhere (the cluster). A contending one (the Waze map) keeps it. */
    if (!t.contend) {
        auto rows = slots_.find(spec.slot);
        if (rows != slots_.end())
            for (const SlotInfo &r : rows->second)
                shown = shown || (r.content != 0 && r.content != spec.scene_id && r.map_status == 3);
    }
    for (uint64_t slot : spec.yield_slots) {
        auto rows = slots_.find(slot);
        if (rows == slots_.end())
            continue;
        /* A HUD probe in one of its pop-up slots, returning: its own row
         * there is no pop-up (the table drops it after the release). */
        const bool probed = probe_.phase == ProbePhase::Returning && probe_.target == i && probe_.slot == slot;
        for (const SlotInfo &r : rows->second)
            shown = shown || (r.content != 0 && !is_guidance(r.content) && (r.map_status == 1 || r.map_status == 2) &&
                              !(probed && r.content == probe_.scene));
    }
    if (shown) {
        if (t.popup_ms < 0)
            log_info("target %s: stock content shows in a slot it gives way to (a pop-up, or parked behind it)", spec.name.c_str());
        t.popup_ms = now_ms;
        return true;
    }
    if (t.popup_ms < 0)
        return false;
    if (now_ms - t.popup_ms < spec.yield_ms)
        return true;
    log_info("target %s: the pop-up has gone; asking again", spec.name.c_str());
    t.popup_ms = -1;
    return false;
}

/* A slot the table names as someone else's is not asked for, unless a
 * contending layer takes it from the stock HMI: the target waits for it to
 * be free. */
bool SlotManager::yields(int i, int64_t now_ms)
{
    const Holder h = other_holder(i);
    if (h != Holder::Foreign && (h != Holder::Stock || t_[i].contend))
        return false;
    if (t_[i].status.state != TargetState::Waiting || t_[i].status.holder != h || t_[i].status.retry_ms >= 0)
        set(i, TargetState::Waiting, h, "slot in use", now_ms, -1);
    return true;
}

void SlotManager::want(int i, bool wanted, bool contend, bool guide_hold, bool yield, bool preload)
{
    t_[i].wanted = wanted && !t_[i].refused;
    t_[i].contend = t_[i].wanted && contend;
    t_[i].guide_hold = guide_hold;
    t_[i].yield = yield;
    t_[i].preload = preload && !t_[i].refused;
}

bool SlotManager::fall_back(int i, const std::string &why, int64_t now_ms)
{
    Target &t = t_[i];
    if (!specs_[i].fallback_scene_id)
        return false;
    log_warn("target %s: scene 0x%llx %s; falling back to 0x%llx until cluster-render restarts",
             specs_[i].name.c_str(), (unsigned long long)specs_[i].scene_id, why.c_str(),
             (unsigned long long)specs_[i].fallback_scene_id);
    take_down(i, now_ms);
    drop_scene(i);
    released_.erase(specs_[i].scene_id);
    unknown_ids_.insert(specs_[i].scene_id);   /* never a HUD probe's scene id */
    specs_[i].scene_id = specs_[i].fallback_scene_id;
    specs_[i].fallback_scene_id = 0;
    t.ladder = 0;
    status_gen_++;
    return true;
}

void SlotManager::follow(int64_t now_ms)
{
    for (size_t k = 0; k < specs_.size(); k++) {
        const int i = (int)k;
        Target &t = t_[i];
        if (specs_[i].follows.empty())
            continue;
        const int lead = index(specs_[i].follows);
        const bool declined = lead >= 0 && !t_[lead].guide_hold;
        if (declined != t.declined)
            log_info("target %s: %s", specs_[i].name.c_str(),
                     declined ? "not held: a layer of the target it follows has guide_hold 0"
                              : "held again while the target it follows is shown");
        t.declined = declined;
        /* The box mapped in the slot, or, while held, within kNotMappedMs of
         * the last pass it was: a take-over's unmap and the HMI's map again
         * behind ours are reported apart. */
        const bool mapped = box_mapped(i);
        if (mapped)
            t.box_ms = now_ms;
        /* Kept through a lock: the lock unmapped the box with ours. */
        const bool boxed = mapped || t.kept || (t.requested && t.box_ms >= 0 && now_ms - t.box_ms < kNotMappedMs);
        if (boxed != t.boxed)
            log_info("target %s: %s; slot 0x%llx %s", specs_[i].name.c_str(),
                     boxed ? "the box is mapped: held while the map is shown" : "no box mapped: not held",
                     (unsigned long long)specs_[i].slot, rows_text(specs_[i].slot).c_str());
        t.boxed = boxed;
        /* While the map is kept through a lock or mapped again after it, a
         * hold stays held only when that lock took it too: kept, mapped
         * again since, or its own slot locked with its loss still to come. */
        const bool lead_kept = lead >= 0 && kept(lead);
        if (!lead_kept)
            t.lock_hold = false;
        if (t.kept)
            t.lock_hold = true;
        const bool lead_on = lead >= 0 && (t_[lead].status.state == TargetState::Shown ||
                                           (lead_kept && (t.kept || (t.requested && (t.lock_hold || locked(i))))));
        const bool shown = lead_on && !declined && boxed;

        SlotInfo row;
        const uint64_t y = yield_to(i, &row);
        if (y != t.yielding) {
            if (y)
                log_info("target %s: hold yields to 0x%llx (class %u, map status %u); slot 0x%llx %s",
                         specs_[i].name.c_str(), (unsigned long long)y, row.klass, row.map_status,
                         (unsigned long long)specs_[i].slot, rows_text(specs_[i].slot).c_str());
            else
                log_info("target %s: hold no longer yields: 0x%llx is not shown in slot 0x%llx",
                         specs_[i].name.c_str(), (unsigned long long)t.yielding, (unsigned long long)specs_[i].slot);
            t.yielding = y;
        }
        if (y && t.requested && !t.lost_parked)
            note_loss(i, "yielded to other content", now_ms);
        if ((y || t.given_up) && (t.requested || t.kept))
            release(i, now_ms);
        want(i, shown && !y && !t.given_up, true);
    }
}

bool SlotManager::takes(int i, uint64_t content) const
{
    const std::vector<uint64_t> &c = specs_[i].take_over_contents;
    return std::find(c.begin(), c.end(), content) != c.end();
}

bool SlotManager::box_mapped(int i) const
{
    auto it = slots_.find(specs_[i].slot);
    if (it == slots_.end())
        return false;
    for (const SlotInfo &s : it->second)
        if (s.map_status && takes(i, s.content))
            return true;
    return false;
}

uint64_t SlotManager::yield_to(int i, SlotInfo *row) const
{
    auto it = slots_.find(specs_[i].slot);
    if (it == slots_.end())
        return 0;
    for (const SlotInfo &s : it->second)
        if (s.content && (s.map_status == 1 || s.map_status == 2) && s.content != specs_[i].scene_id &&
            !takes(i, s.content)) {
            *row = s;
            return s.content;
        }
    return 0;
}

void SlotManager::note_loss(int i, const char *how, int64_t now_ms, bool move)
{
    Target &t = t_[i];
    if (specs_[i].follows.empty() || (locked(i) && !move) || t.given_up)
        return;
    t.losses.push_back(now_ms);
    while (now_ms - t.losses.front() > kHoldLossMs)
        t.losses.erase(t.losses.begin());
    if ((int)t.losses.size() <= kHoldLosses)
        return;
    t.given_up = true;
    log_warn("target %s: hold given up: its scene %s, %zu losses within %lld s; not asked for again until "
             "cluster-render restarts; slot 0x%llx %s",
             specs_[i].name.c_str(), how, t.losses.size(), (long long)(kHoldLossMs / 1000),
             (unsigned long long)specs_[i].slot, rows_text(specs_[i].slot).c_str());
}

uint64_t SlotManager::reported_slot(int i, const std::map<uint64_t, std::vector<SlotInfo>> &rows,
                                    std::string *why) const
{
    /* A disabled slot's rows are as the lock found them, not where the box
     * goes. */
    const std::vector<uint64_t> &allowed = specs_[i].table_slots;
    int best = 0;
    const SlotInfo *box = nullptr;
    for (uint64_t id : allowed) {
        auto r = rows.find(id);
        if (r == rows.end())
            continue;
        for (const SlotInfo &s : r->second) {
            if (!s.status || !s.map_status || !takes(i, s.content))
                continue;
            const int rank = (s.map_status == 1 || s.map_status == 2 ? 2 : 1) * 2 + (id == specs_[i].slot);
            if (rank > best) {
                best = rank;
                box = &s;
            }
        }
    }
    char b[96];
    if (box) {
        std::snprintf(b, sizeof b, "where the slot table reports 0x%llx (class %u, map status %u)",
                      (unsigned long long)box->content, box->klass, box->map_status);
        *why = b;
        return box->slot;
    }
    return 0;
}

void SlotManager::move_hold(int i, uint64_t slot, const std::string &why, int64_t now_ms)
{
    Target &t = t_[i];
    TargetSpec &spec = specs_[i];
    char was[48] = "no slot before";
    if (spec.slot)
        std::snprintf(was, sizeof was, "was slot 0x%llx%s", (unsigned long long)spec.slot,
                      t.requested ? ", released there" : "");
    log_info("target %s: hold moves to slot 0x%llx, %s (%s); ours 0x%llx; slot 0x%llx %s", spec.name.c_str(),
             (unsigned long long)slot, why.c_str(), was, (unsigned long long)spec.scene_id, (unsigned long long)slot,
             rows_text(slot).c_str());
    if (spec.slot)
        note_loss(i, "moved with the box to another slot", now_ms, true);
    take_down(i, now_ms);
    spec.slot = slot;
    status_gen_++;
    t.verdict = false;
    t.removed_ms = -1;
    t.not_ready = 0;
    t.slot_away = t.lock_away = t.lock_seen = t.lost_parked = false;
    t.ahead.clear();
    t.fresh_retry = false;
    const TargetStatus &st = t.status;
    if (st.state == TargetState::Waiting && st.retry_ms > now_ms)
        set(i, TargetState::Waiting, Holder::None, st.reason, now_ms, st.retry_ms);
    else
        set(i, TargetState::Idle, Holder::None, "", now_ms);
}

void SlotManager::end_alt(int i, const char *why)
{
    TargetSpec &spec = specs_[i];
    if (!spec.alt_slot)
        return;
    log_info("target %s: stays in slot 0x%llx for the rest of the process, no move to 0x%llx: %s; slot 0x%llx %s",
             spec.name.c_str(), (unsigned long long)spec.slot, (unsigned long long)spec.alt_slot, why,
             (unsigned long long)spec.slot, rows_text(spec.slot).c_str());
    spec.alt_slot = 0;
    t_[i].alt_since_ms = -1;
    status_gen_++;
}

void SlotManager::end_alts(const char *why)
{
    for (size_t i = 0; i < specs_.size(); i++)
        end_alt((int)i, why);
}

void SlotManager::check_alt(int i, int64_t now_ms)
{
    TargetSpec &spec = specs_[i];
    Target &t = t_[i];
    if (!spec.alt_slot)
        return;
    const int own = slot_status(spec.slot), alt = slot_status(spec.alt_slot);
    if (own > 0) {
        end_alt(i, "its slot reported enabled");
        return;
    }
    if (alt <= 0) {
        t.alt_since_ms = -1;
        return;
    }
    if (t.alt_since_ms < 0)
        t.alt_since_ms = now_ms;
    if (now_ms - t.alt_since_ms < kAltMs)
        return;
    std::string yields;
    char b[24];
    for (uint64_t s : spec.alt_yield_slots) {
        std::snprintf(b, sizeof b, "0x%llx", (unsigned long long)s);
        yields += (yields.empty() ? "" : ",") + std::string(b);
    }
    log_info("target %s: moves to its alternate slot 0x%llx, %ux%u, yield slots %s, for the rest of the process: the "
             "slot table has reported it enabled and slot 0x%llx %s for %lld ms, 0x%llx never enabled since the start; "
             "slot 0x%llx %s",
             spec.name.c_str(), (unsigned long long)spec.alt_slot, spec.alt_width, spec.alt_height,
             yields.empty() ? "none" : yields.c_str(), (unsigned long long)spec.slot,
             own < 0 ? "not listed" : "disabled", (long long)(now_ms - t.alt_since_ms),
             (unsigned long long)spec.slot, (unsigned long long)spec.alt_slot, rows_text(spec.alt_slot).c_str());
    take_down(i, now_ms);
    drop_scene(i);
    /* A new target, every count from 0, nothing wanted: its clients' layers
     * are of the old size until they connect again; the next pass's wants
     * are of what is left. */
    Target fresh;
    fresh.since_ms = now_ms;
    t = fresh;
    spec.alt_from = spec.slot;
    spec.slot = spec.alt_slot;
    spec.width = spec.alt_width;
    spec.height = spec.alt_height;
    spec.yield_slots = spec.alt_yield_slots;
    spec.alt_slot = 0;
    status_gen_++;
    if (on_retarget)
        on_retarget(i, now_ms);
}

void SlotManager::note_ahead(int i)
{
    auto it = slots_.find(specs_[i].slot);
    if (it == slots_.end())
        return;
    for (const SlotInfo &s : it->second)
        if (s.map_status != 0 && holder_of(s.content, s.slot) == Holder::Stock)
            t_[i].ahead.insert(s.content);
}

std::string SlotManager::rows_text(uint64_t slot) const
{
    auto it = slots_.find(slot);
    if (it == slots_.end() || it->second.empty())
        return "not reported";
    std::string s = "status " + std::to_string(it->second.front().status) + ":";
    char b[80];
    for (const SlotInfo &r : it->second) {
        std::snprintf(b, sizeof b, "%s 0x%llx class %u map %u", &r == &it->second.front() ? "" : ",",
                      (unsigned long long)r.content, r.klass, r.map_status);
        s += b;
    }
    return s;
}

std::string SlotManager::table_text() const
{
    std::string s;
    char b[40];
    for (const auto &kv : slots_) {
        if (kv.second.empty())
            continue;
        std::snprintf(b, sizeof b, "slot 0x%llx ", (unsigned long long)kv.first);
        s += b + rows_text(kv.first) + "\n";
    }
    return s;
}

void SlotManager::log_incident(int i, TargetState s, Holder h, const std::string &reason)
{
    Target &t = t_[i];
    std::string why;
    auto has = [&reason](const char *x) { return reason.find(x) != std::string::npos; };
    if (!loss_hint_.empty())
        why = loss_hint_;
    else if (s == TargetState::Unavailable)
        why = "display service gone";
    else if (s == TargetState::Parked)
        why = "parked behind other content";
    else if (reason == kPopupReason)
        why = "yielded to a pop-up";
    else if (locked(i) || reason == "slot locked")
        why = "slot locked";
    else if (h == Holder::Stock)
        why = "taken by the stock HMI";
    else if (h == Holder::Foreign)
        why = "taken by other content";
    else if (has("fetch removed"))
        why = "KOMBI removal";
    else if (has("offer stopped"))
        why = "stream gone";
    else if (has("unmapped") || has("not mapped"))
        why = "unmap";
    else if (has("not rendered"))
        why = "renderer unsubscribed";
    else
        why = reason.empty() ? std::string(target_state_name(s)) : reason;
    loss_hint_.clear();
    const std::string budget = budget_text ? ", " + budget_text() : std::string();
    log_warn("INCIDENT target %s lost: %s%s, since-shown %lld s", specs_[i].name.c_str(), why.c_str(), budget.c_str(),
             (long long)(t.incident_shown_ms / 1000));
    t.incident_logged = true;
    if (s == TargetState::Unavailable)
        gone_logged_ = true;
}

void SlotManager::set(int i, TargetState s, Holder h, const std::string &reason, int64_t now_ms, int64_t retry_ms)
{
    Target &t = t_[i];
    TargetStatus &st = t.status;
    if (specs_[i].follows.empty() && !quiet_) {
        if (st.state == TargetState::Shown && s != TargetState::Shown && s != TargetState::Lingering && t.wanted) {
            t.incident_ms = now_ms;
            t.incident_shown_ms = now_ms - t.shown_ms;
            t.incident_logged = false;
            t.incident_asked = false;
            /* A loss the next table report decides: logged once it has. */
            if (!t.verdict)
                log_incident(i, s, h, reason);
        } else if (t.incident_ms >= 0) {
            /* The loss's first state once the verdict is in, or given up. */
            if (!t.incident_logged && !t.verdict)
                log_incident(i, s == TargetState::Shown ? st.state : s, s == TargetState::Shown ? st.holder : h,
                             s == TargetState::Shown ? st.reason : reason);
            if (s == TargetState::Shown) {
                const char *path = !t.incident_asked ? "shown again by the display"
                                   : t.remapped        ? "fast re-map"
                                                       : "full request";
                log_warn("INCIDENT target %s back after %lld ms, %s", specs_[i].name.c_str(),
                         (long long)(now_ms - t.incident_ms), path);
                t.incident_ms = -1;
            } else if ((s == TargetState::Idle || s == TargetState::Loading || s == TargetState::Loaded) && !t.wanted) {
                log_warn("INCIDENT target %s not back: released after %lld ms", specs_[i].name.c_str(),
                         (long long)(now_ms - t.incident_ms));
                t.incident_ms = -1;
            }
        }
    }
    if (st.state != s && !specs_[i].follows.empty())
        log_info("target %s: hold %s (was %s)%s%s; ours 0x%llx; slot 0x%llx %s", specs_[i].name.c_str(),
                 target_state_name(s), target_state_name(st.state), reason.empty() ? "" : ": ", reason.c_str(),
                 (unsigned long long)specs_[i].scene_id, (unsigned long long)specs_[i].slot,
                 rows_text(specs_[i].slot).c_str());
    if (st.state != s || st.holder != h || st.reason != reason)
        status_gen_++;
    if (st.state != s)
        t_[i].since_ms = now_ms;
    st.state = s;
    st.holder = h;
    st.reason = reason;
    st.retry_ms = retry_ms;
    if (s != TargetState::Waiting)
        t_[i].fresh_retry = false;   /* only the fresh-retry wait may request early */
}

/* Out of the display's slot; the scene stays published. */
void SlotManager::take_down(int i, int64_t now_ms)
{
    Target &t = t_[i];
    if (!t.requested && !t.kept && !t.loaded)
        return;
    if (port_->available()) {
        port_->release(specs_[i]);
        released_[specs_[i].scene_id] = now_ms;
    }
    t.requested = false;
    t.kept = t.remap = t.lock_takeover = t.lock_hold = false;
    t.loaded = t.from_load = t.load_done = t.unmapping = t.reshow = false;
    t.still_mapped_ms = -1;
    t.unmapped_ms = -1;
    t.status.rendering = Rendering::None;
    status_gen_++;
}

void SlotManager::on_other_fetch_failed(uint64_t content, int64_t now_ms)
{
    for (auto it = failed_fetch_.begin(); it != failed_fetch_.end();)
        it = now_ms - it->second > kHiddenWindowMs ? failed_fetch_.erase(it) : std::next(it);
    failed_fetch_[content] = now_ms;
}

void SlotManager::on_other_unmapped(uint64_t content, int64_t now_ms)
{
    auto f = failed_fetch_.find(content);
    if (f == failed_fetch_.end())
        return;
    const int64_t after = now_ms - f->second;
    failed_fetch_.erase(f);
    if (after > kHiddenWindowMs)
        return;
    bool listed = false;
    for (size_t i = 0; i < specs_.size(); i++) {
        auto rows = slots_.find(specs_[i].slot);
        if (rows == slots_.end())
            continue;
        bool in_slot = false;
        for (const SlotInfo &s : rows->second)
            in_slot = in_slot || s.content == content;
        if (!in_slot || !specs_[i].take_over_stock || !specs_[i].follows.empty() ||
            t_[i].status.state != TargetState::Shown)
            continue;
        listed = true;
        reshow((int)i, content, now_ms);
    }
    if (!listed)
        log_info("display: 0x%llx unmapped %lld ms after its fetch failed; no shown target's slot lists it",
                 (unsigned long long)content, (long long)after);
}

void SlotManager::drop_scene(int i)
{
    if (!t_[i].scene)
        return;
    scenes_->unpublish(specs_[i]);
    subs_.erase(specs_[i].scene_id);
    t_[i].scene = false;
    t_[i].resend_due = false;
    status_gen_++;
}

void SlotManager::republish(int i, int64_t now_ms)
{
    const TargetSpec &spec = specs_[i];
    Target &t = t_[i];
    log_info("target %s: its scene file replaced: scene 0x%llx published again in place, the slot kept",
             spec.name.c_str(), (unsigned long long)spec.scene_id);
    scenes_->unpublish(spec);
    subs_[spec.scene_id] = Subscribers();   /* its renderer subscribes again */
    t.scene_ms = now_ms;
    status_gen_++;
    std::string err;
    if (scenes_->publish(spec, &err))
        return;
    t.scene = false;
    subs_.erase(spec.scene_id);
    take_down(i, now_ms);
    wait(i, Holder::None, true, "scene: " + err, now_ms);
}

void SlotManager::unpublish_all()
{
    for (size_t i = 0; i < t_.size(); i++)
        drop_scene((int)i);
}

bool SlotManager::subscribed(uint64_t scene_id) const
{
    auto s = subs_.find(scene_id);
    return s != subs_.end() && !s->second.empty();
}

bool SlotManager::fetched(int target) const
{
    const TargetState s = t_[target].status.state;
    return s == TargetState::Shown || s == TargetState::Lingering || s == TargetState::Parked ||
           (s == TargetState::Loaded && t_[target].load_done);
}

bool SlotManager::other_fetched(int i) const
{
    for (size_t j = 0; j < t_.size(); j++)
        if ((int)j != i && fetched((int)j))
            return true;
    return false;
}

bool SlotManager::settled(int i, int64_t now_ms) const
{
    auto r = released_.find(specs_[i].scene_id);
    return r == released_.end() || now_ms - r->second >= kConfirmMs ||
           (port_->confirmed(specs_[i]) && !subscribed(specs_[i].scene_id));
}

/* Released because nothing wants it: the stock HMI's content is shown again
 * because of us, so the take-overs' count starts over (their 1.5 s spacing
 * stays). A hold's starts over only after kTakeOverSettleMs shown: the map
 * it follows can come and go faster than that. */
void SlotManager::release(int i, int64_t now_ms)
{
    Target &t = t_[i];
    take_down(i, now_ms);
    t.ladder = 0;
    t.removed_ms = -1;
    if (specs_[i].follows.empty()) {
        t.takeovers = 0;
        t.takeover_ms = t.takeover_sent_ms + kTakeOverMs[0];
    }
    set(i, TargetState::Idle, Holder::None, "", now_ms);
}

void SlotManager::wait(int i, Holder h, bool use_ladder, const std::string &reason, int64_t now_ms, int64_t from_ms,
                       int64_t min_ms)
{
    Target &t = t_[i];
    int64_t retry = -1;
    if (use_ladder) {
        retry = (from_ms >= 0 ? from_ms : now_ms) + std::max(kLadder[std::min(t.ladder, kLadderSteps - 1)], min_ms);
        t.ladder++;
    }
    /* A slot already reported away (the report can come before the loss)
     * counts from the start of the wait. */
    auto a = away_.find(specs_[i].slot);
    t.slot_away = a != away_.end() && a->second;
    t.lock_away = locked(i);
    set(i, TargetState::Waiting, h, reason, now_ms, retry);
}

bool SlotManager::prepare(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (t.scene) {
        t.resend_due = true;
    } else {
        const int other = by_published(spec.scene_id);   /* released: scene_busy */
        if (other >= 0) {
            log_info("target %s: unpublishing its released scene 0x%llx for target %s", specs_[other].name.c_str(),
                     (unsigned long long)spec.scene_id, spec.name.c_str());
            drop_scene(other);
        }
        std::string err;
        if (!scenes_->publish(spec, &err)) {
            wait(i, Holder::None, true, "scene: " + err, now_ms);
            return false;
        }
        t.scene = true;
        t.scene_ms = now_ms;
        t.fresh_retries = 0;
        subs_[spec.scene_id] = Subscribers();
        status_gen_++;
    }
    auto r = released_.find(spec.scene_id);
    if (r != released_.end()) {
        const bool confirmed = port_->confirmed(spec), unsubscribed = !subscribed(spec.scene_id);
        if (confirmed && unsubscribed)
            log_info("target %s: asking for scene 0x%llx %lld ms after its release, which the display confirmed%s",
                     spec.name.c_str(), (unsigned long long)spec.scene_id, (long long)(now_ms - r->second),
                     sub_lines_ ? " and its renderer unsubscribed" : "");
        else
            log_warn("target %s: asking for scene 0x%llx %lld ms after its release, without %s",
                     spec.name.c_str(), (unsigned long long)spec.scene_id, (long long)(now_ms - r->second),
                     !confirmed && !unsubscribed ? "the display's confirmation or its renderer unsubscribing"
                     : !confirmed                ? "the display's confirmation"
                                                 : "its renderer unsubscribing");
        released_.erase(r);
    }
    return true;
}

void SlotManager::acquire(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (probe_on(i) && probe_.requests > 0) {
        /* One request per probe: never asked for again in S. */
        probe_end(probe_.shown_at_ms >= 0 ? "cut_short" : "not_shown", "asked for again", now_ms);
        return;
    }
    if (scene_busy(i)) {
        set(i, TargetState::Waiting, Holder::None, "scene id in use by another target", now_ms, now_ms);
        return;
    }
    preparing_ = i;
    const bool prepared = prepare(i, now_ms);
    preparing_ = -1;
    if (!prepared)
        return;
    t.requested = true;
    t.remapped = false;
    t.incident_asked = true;
    t.last_request_ms = t.mapped_ms = now_ms;
    t.mapped_seq = ++mapped_seq_;
    t.first_show = true;
    t.lock_seen = locked(i);
    t.lost_parked = false;
    t.unmapped_ms = -1;
    t.ahead.clear();
    if (!spec.follows.empty())
        note_ahead(i);
    t.watch_ms = now_ms;
    port_->request(spec);
    set(i, TargetState::Acquiring, Holder::None, "", now_ms);
    if (probe_on(i)) {
        probe_.request_ms = now_ms;
        probe_.requests++;
        status_gen_++;
    }
}

void SlotManager::load(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (scene_busy(i) || scene_wanted(i)) {
        set(i, TargetState::Waiting, Holder::None, "scene id in use by another target", now_ms, now_ms);
        return;
    }
    preparing_ = i;
    const bool prepared = prepare(i, now_ms);
    preparing_ = -1;
    if (!prepared)
        return;
    log_info("target %s: a layer has preload 1: fetching scene 0x%llx, not mapping it", spec.name.c_str(),
             (unsigned long long)spec.scene_id);
    t.loaded = true;
    t.load_done = t.unmapping = false;
    t.still_mapped_ms = -1;
    t.last_request_ms = t.watch_ms = t.load_ms = now_ms;
    t.unmapped_ms = -1;
    port_->load(spec);
    set(i, TargetState::Loading, Holder::None, "", now_ms);
}

bool SlotManager::unmap(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (!t.requested || !port_->unmap(spec))
        return false;
    log_info("target %s: not wanted: scene 0x%llx unmapped, kept fetched while a layer has preload 1",
             spec.name.c_str(), (unsigned long long)spec.scene_id);
    to_loaded(i, now_ms);
    return true;
}

void SlotManager::reshow(int i, uint64_t other, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (!spec.take_over_stock || !spec.follows.empty() || !t.requested || t.status.state != TargetState::Shown ||
        !port_->unmap(spec))
        return;
    log_warn("INCIDENT target %s hidden: the display unmapped 0x%llx after its fetch failed, which hides slot 0x%llx "
             "on the KOMBI; unmapping scene 0x%llx, kept fetched, and mapping it again once the slot table reports "
             "it unmapped; slot %s",
             spec.name.c_str(), (unsigned long long)other, (unsigned long long)spec.slot,
             (unsigned long long)spec.scene_id, rows_text(spec.slot).c_str());
    to_loaded(i, now_ms);
    t.reshow = true;
}

void SlotManager::to_loaded(int i, int64_t now_ms)
{
    Target &t = t_[i];
    t.requested = false;
    t.loaded = t.load_done = t.unmapping = true;
    t.still_mapped_ms = -1;
    t.remap = t.from_load = t.lock_takeover = false;
    t.unmapped_ms = -1;
    t.status.rendering = Rendering::None;
    t.ladder = 0;
    t.removed_ms = -1;
    /* The stock HMI's content shows again because of us, as at a release. */
    t.takeovers = 0;
    t.takeover_ms = t.takeover_sent_ms + kTakeOverMs[0];
    set(i, TargetState::Loaded, Holder::None, "", now_ms);
}

void SlotManager::tick_loaded(int i, int64_t now_ms, bool *poll_slots)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    const TargetState s = t.status.state;
    if (!loads(i) && !t.wanted) {
        log_info("target %s: no layer has preload 1: its %s scene 0x%llx released", spec.name.c_str(),
                 target_state_name(s), (unsigned long long)spec.scene_id);
        take_down(i, now_ms);
        set(i, TargetState::Idle, Holder::None, "", now_ms);
        return;
    }
    if (s != TargetState::Loading && !t.load_done) {
        /* Taken out of Loading before its fetch completed: loaded again. */
        log_info("target %s: its load of scene 0x%llx was left before the fetch completed (target %s): released, "
                 "loaded again",
                 spec.name.c_str(), (unsigned long long)spec.scene_id, target_state_name(s));
        take_down(i, now_ms);
        set(i, TargetState::Idle, Holder::None, "", now_ms);
        return;
    }
    if (t.still_mapped_ms >= 0 && now_ms - t.still_mapped_ms >= kNotMappedMs) {
        log_warn("target %s: unmapped, and the slot table reports scene 0x%llx mapped for %lld ms since; releasing "
                 "it and loading it again; slot 0x%llx %s",
                 spec.name.c_str(), (unsigned long long)spec.scene_id, (long long)(now_ms - t.still_mapped_ms),
                 (unsigned long long)spec.slot, rows_text(spec.slot).c_str());
        take_down(i, now_ms);
        wait(i, Holder::None, true, "unmapped, still mapped", now_ms);
        return;
    }
    if (s == TargetState::Loading) {
        if (now_ms - t.since_ms < kStartTimeoutMs)
            return;
        const bool accepted = port_->fetch_accepted(spec), stalled = accepted || t.no_fetch > 0;
        port_->no_answer(spec, now_ms);
        take_down(i, now_ms);
        if (stalled)
            stalled_fetch(i, stall_text(accepted), now_ms);
        wait(i, Holder::None, true, accepted ? "fetch accepted, never completed" : "no answer from the display", now_ms);
        return;
    }
    if (!t.wanted) {
        if (s != TargetState::Loaded)
            set(i, TargetState::Loaded, Holder::None, "", now_ms);
        else if (now_ms - t.since_ms >= kLadderResetMs)
            t.ladder = 0;
        return;
    }
    if (t.reshow && t.unmapping) {
        if (now_ms - t.since_ms < kNotMappedMs) {
            *poll_slots = true;
            return;
        }
        log_warn("target %s: unmapped to show it again, and no slot table has reported scene 0x%llx unmapped in "
                 "%lld ms; releasing it and asking for it in full; slot 0x%llx %s",
                 spec.name.c_str(), (unsigned long long)spec.scene_id, (long long)(now_ms - t.since_ms),
                 (unsigned long long)spec.slot, rows_text(spec.slot).c_str());
        take_down(i, now_ms);
        set(i, TargetState::Waiting, Holder::None, "hidden, not unmapped", now_ms, now_ms);
        return;
    }
    if (now_ms - t.last_request_ms < kMinRequestGapMs)
        return;
    if (yields(i, now_ms) || lock_holds(i, now_ms)) {
        *poll_slots = true;
        return;
    }
    remap(i, now_ms);
}

bool SlotManager::keep(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (probe_on(i))
        return false;   /* a probe keeps nothing through a lock: released, it ends */
    if (!t.requested || !port_->keep(spec))
        return false;
    log_info("target %s: slot 0x%llx locked: the display unmapped scene 0x%llx and keeps it fetched; it is mapped "
             "again once the slot is back (kept %lld s at most)",
             spec.name.c_str(), (unsigned long long)spec.slot, (unsigned long long)spec.scene_id,
             (long long)(kKeepMs / 1000));
    t.requested = false;
    t.kept = true;
    t.lock_hold = !spec.follows.empty();
    t.kept_ms = now_ms;
    /* A new lock: a hold it did not take is held only while its own slot
     * is locked. */
    for (size_t j = 0; j < specs_.size(); j++)
        if (specs_[j].follows == spec.name && !t_[j].kept)
            t_[j].lock_hold = false;
    t.remap = t.lock_takeover = false;
    t.unmapped_ms = -1;
    t.verdict = false;
    t.removed_ms = -1;
    t.not_ready = 0;
    t.status.rendering = Rendering::None;
    set(i, TargetState::Waiting, Holder::None, "slot locked", now_ms, -1);
    return true;
}

void SlotManager::remap(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    const bool loaded = t.loaded;
    if (!port_->remap(spec, now_ms)) {
        if (loaded)
            log_info("target %s: wanted, and the display no longer holds its loaded scene 0x%llx: released, asked "
                     "for in full",
                     spec.name.c_str(), (unsigned long long)spec.scene_id);
        else
            log_info("target %s: slot 0x%llx back after %lld ms locked, and the display no longer holds scene 0x%llx: "
                     "released, asked for in full",
                     spec.name.c_str(), (unsigned long long)spec.slot, (long long)(now_ms - t.kept_ms),
                     (unsigned long long)spec.scene_id);
        take_down(i, now_ms);
        set(i, TargetState::Waiting, Holder::None, loaded ? "loaded scene dropped" : "slot free again", now_ms, now_ms);
        return;
    }
    if (t.reshow)
        log_info("target %s: scene 0x%llx reported unmapped: mapping it again, no fetch", spec.name.c_str(),
                 (unsigned long long)spec.scene_id);
    else if (loaded)
        log_info("target %s: wanted: mapping its loaded scene 0x%llx, no fetch, %lld ms after the fetch",
                 spec.name.c_str(), (unsigned long long)spec.scene_id, (long long)(now_ms - t.last_request_ms));
    else
        log_info("target %s: slot 0x%llx back after %lld ms locked: mapping its kept scene 0x%llx again, no fetch",
                 spec.name.c_str(), (unsigned long long)spec.slot, (long long)(now_ms - t.kept_ms),
                 (unsigned long long)spec.scene_id);
    t.kept = t.loaded = t.load_done = t.unmapping = t.reshow = false;
    t.still_mapped_ms = -1;
    t.from_load = loaded;
    t.requested = true;
    t.remap = t.remapped = t.incident_asked = true;
    t.lock_takeover = spec.take_over_stock && !loaded;
    t.last_request_ms = t.mapped_ms = now_ms;
    t.mapped_seq = ++mapped_seq_;
    t.first_show = true;
    t.lock_seen = false;
    t.lost_parked = false;
    t.unmapped_ms = -1;
    /* A renderer that unsubscribed meanwhile gets the scene whole when it
     * subscribes again. */
    t.resend_due = sub_lines_ && !subscribed(spec.scene_id);
    if (!spec.follows.empty()) {
        t.ahead.clear();
        note_ahead(i);
        t.box_ms = now_ms;   /* the HMI maps its box again with the unlock */
    }
    set(i, TargetState::Acquiring, Holder::None, "", now_ms);
}

bool SlotManager::remap_due(int i, int64_t now_ms)
{
    const Target &t = t_[i];
    return t.kept && t.wanted && port_->available() && !lock_trusted(i, now_ms) &&
           now_ms - t.last_request_ms >= kMinRequestGapMs;
}

void SlotManager::drop_kept(const char *why, int64_t now_ms)
{
    /* HUD probe: a KOMBI that restarts goes silent before Dcsm2 goes away.
     * The probe ends, a display loss within kHudProbeLossMs of this still
     * counts as its, and no probe starts for as long (slots.h). */
    silent_ms_ = now_ms;
    silent_why_ = why;
    status_gen_++;
    if (probe_running()) {
        probe_.silent_ms = now_ms;
        probe_end(probe_.shown_at_ms >= 0 ? "cut_short" : "not_shown", why, now_ms);
    } else if (now_ms <= probe_loss_until()) {
        probe_.silent_ms = now_ms;
        log_info("hud probe %llu: %s %lld ms after it ended: the display service going away within %lld ms counts as "
                 "its",
                 (unsigned long long)probe_.seq, why, (long long)(now_ms - probe_.ended_ms),
                 (long long)kHudProbeLossMs);
    }
    for (size_t k = 0; k < t_.size(); k++) {
        const int i = (int)k;
        if (t_[i].loaded) {
            log_info("target %s: %s: its loaded scene 0x%llx released; fetched again on the ladder",
                     specs_[i].name.c_str(), why, (unsigned long long)specs_[i].scene_id);
            take_down(i, now_ms);
            wait(i, Holder::None, true, why, now_ms);
            continue;
        }
        if (!t_[i].kept)
            continue;
        log_info("target %s: %s: its kept scene 0x%llx released; asked for in full once the slot is back",
                 specs_[i].name.c_str(), why, (unsigned long long)specs_[i].scene_id);
        take_down(i, now_ms);
        set(i, TargetState::Waiting, Holder::None, "slot locked", now_ms, now_ms);
    }
}

void SlotManager::on_availability(bool up, int64_t now_ms)
{
    if (on_display)
        on_display(up, now_ms);
    if (!up)
        probe_display_gone(now_ms);
    if (!slots_.empty())
        status_gen_++;
    slots_.clear();
    slot_seq_.clear();
    away_.clear();
    disabled_.clear();
    for (Target &t : t_)
        t.alt_since_ms = -1;   /* the reports start over */
    if (up) {
        available_since_ms_ = now_ms;
        boot_hold_ = port_->slot_table();
        if (boot_hold_)
            log_info("display service up: the first request waits for the slot table to show the stock HMI's content "
                     "mapped, %lld s at most",
                     (long long)(kBootHoldMs / 1000));
        return;
    }
    available_since_ms_ = -1;
    boot_hold_ = false;
    released_.clear();
    /* A cluster restart takes the display service with it: logged with the
     * target mapped last, for reading the log. */
    int last = -1;
    for (size_t i = 0; i < t_.size(); i++)
        if (now_ms - t_[i].mapped_ms <= kMappingLogMs && (last < 0 || t_[i].mapped_seq > t_[last].mapped_seq))
            last = (int)i;
    if (last >= 0) {
        log_warn("target %s: the display service went away %lld ms after its mapping (target %s)",
                 specs_[last].name.c_str(), (long long)(now_ms - t_[last].mapped_ms),
                 target_state_name(t_[last].status.state));
        /* One incident, one line: the event is not logged again. */
        t_[last].mapped_ms = kNoMapping;
        t_[last].first_show = false;
    }
    for (Target &t : t_)
        t.verdict = false;
    gone_logged_ = false;
    /* The display is gone, and with it every mapping: nothing to release. */
    for (size_t i = 0; i < t_.size(); i++) {
        t_[i].requested = false;
        t_[i].no_fetch = 0;
        t_[i].kept = t_[i].remap = t_[i].lock_takeover = t_[i].lock_hold = false;
        t_[i].loaded = t_[i].from_load = t_[i].load_done = t_[i].unmapping = t_[i].reshow = false;
        t_[i].still_mapped_ms = -1;
        t_[i].stuck = 0;
        t_[i].status.rendering = Rendering::None;
        set((int)i, t_[i].wanted ? TargetState::Unavailable : TargetState::Idle, Holder::None,
            t_[i].wanted ? "display service not available" : "", now_ms);
    }
    if (gone_logged_ && on_display_gone)
        on_display_gone(now_ms);
    gone_logged_ = false;
}

void SlotManager::on_shown(uint64_t scene_id, int64_t now_ms)
{
    int i = by_scene(scene_id);
    if (i < 0)
        return;
    const TargetState s = t_[i].status.state;
    if (s != TargetState::Acquiring && s != TargetState::Parked)
        return;   /* a late answer to a request taken down since */
    if (s == TargetState::Parked)
        log_info("target %s: shown, after %lld ms parked", specs_[i].name.c_str(),
                 (long long)(now_ms - t_[i].since_ms));
    charge_resend(i, now_ms);
    t_[i].lost_parked = false;
    t_[i].unmapped_ms = -1;
    end_alt(i, "shown there");
    set(i, TargetState::Shown, Holder::Us, "", now_ms);
    Target &t = t_[i];
    t.remap = t.from_load = t.lock_takeover = false;
    t.shown_ms = t.check_ms = now_ms;
    if (t.first_show) {
        t.first_show = false;
        t.mapped_ms = now_ms;
        t.mapped_seq = ++mapped_seq_;
    }
    t.removed_ms = -1;
    t.no_fetch = t.stuck = 0;
    verify(i, now_ms);
    if (probe_on(i) && probe_.phase == ProbePhase::Asking && t.status.state == TargetState::Shown) {
        probe_.phase = ProbePhase::Shown;
        probe_.shown_at_ms = now_ms;
        probe_.rendering = t.status.rendering;
        probe_.verified = t.status.rendering == Rendering::Verified;
        log_info("hud probe %llu: shown in slot 0x%llx after %lld ms; %s", (unsigned long long)probe_.seq,
                 (unsigned long long)probe_.slot, (long long)(now_ms - probe_.start_ms), probe_rows().c_str());
        status_gen_++;
        probe_event("shown", now_ms);
    }
}

void SlotManager::on_fetched(uint64_t scene_id, int64_t now_ms)
{
    const int i = by_scene(scene_id);
    if (i < 0)
        return;
    Target &t = t_[i];
    t.no_fetch = t.stuck = 0;
    if (!t.loaded || t.status.state != TargetState::Loading)
        return;
    t.load_done = true;
    log_info("target %s: loaded: scene 0x%llx fetched %lld ms after the fetch, not mapped", specs_[i].name.c_str(),
             (unsigned long long)scene_id, (long long)(now_ms - t.last_request_ms));
    charge_resend(i, now_ms);
    set(i, TargetState::Loaded, Holder::None, "", now_ms);
}

void SlotManager::on_parked(uint64_t scene_id, int64_t now_ms)
{
    int i = by_scene(scene_id);
    if (i < 0)
        return;
    const TargetState s = t_[i].status.state;
    if (s == TargetState::Lingering) {
        if (!loads(i) || !unmap(i, now_ms))
            release(i, now_ms);   /* nobody wants it and nothing of it is on screen */
        return;
    }
    if (s == TargetState::Shown && !specs_[i].follows.empty()) {
        note_loss(i, "parked again behind other content", now_ms);
        t_[i].lost_parked = true;   /* the yield it may lead to is the same loss */
    }
    if (s == TargetState::Acquiring || s == TargetState::Shown)
        park(i, now_ms);
}

/* A warm scene the display has fetched again went whole to its renderer
 * when it subscribed: charged to the byte budget then, once, since a fetch
 * the display fails sends nothing. */
void SlotManager::charge_resend(int i, int64_t now_ms)
{
    if (!t_[i].resend_due)
        return;
    t_[i].resend_due = false;
    scenes_->resent(specs_[i], now_ms);
}

/* Mapped and fetched, invisible behind the content the slot shows, until
 * the display shows it: no timeout. The table names who is shown. */
void SlotManager::park(int i, int64_t now_ms)
{
    charge_resend(i, now_ms);
    t_[i].unmapped_ms = -1;
    t_[i].remap = t_[i].from_load = false;   /* flushes stay held while parked */
    const Holder h = other_holder(i);
    log_info("target %s: %s in slot 0x%llx", specs_[i].name.c_str(), parked_reason(h).c_str(),
             (unsigned long long)specs_[i].slot);
    set(i, TargetState::Parked, h, parked_reason(h), now_ms);
    t_[i].status.rendering = Rendering::None;
    port_->refresh_slots();
}

/* Parked behind the stock HMI's content while a layer contends: that
 * content is unmapped as the HMI, so the display shows ours (and the HMI's,
 * mapped again, parks behind it). Only content of the stock HMI, only in the
 * target's own slot, and spaced by kTakeOverMs[]. */
void SlotManager::take_over(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    if (!spec.take_over_stock || !t.contend || (now_ms < t.takeover_ms && !t.lock_takeover))
        return;
    const SlotInfo *row = holder_row(i);
    if (!row || holder_of(row->content, row->slot) != Holder::Stock)
        return;
    /* Copies: a take-over's answer can replace the rows. */
    std::vector<SlotInfo> unmapped(1, *row), behind;
    if (!spec.follows.empty()) {
        if (!takes(i, row->content))
            return;   /* follow() yields to it */
        for (const SlotInfo &s : slots_[spec.slot])
            if (s.map_status == 3 && holder_of(s.content, s.slot) == Holder::Stock && takes(i, s.content))
                (t.ahead.count(s.content) ? unmapped : behind).push_back(s);
    }
    const int64_t gap = kTakeOverMs[std::min(t.takeovers, kTakeOverSteps - 1)];
    const bool after_lock = t.lock_takeover && now_ms < t.takeover_ms;
    t.lock_takeover = false;
    t.takeovers++;
    t.takeovers_total++;
    t.takeover_sent_ms = now_ms;
    t.takeover_ms = now_ms + gap;
    auto list = [](const std::vector<SlotInfo> &rows) {
        std::string s;
        char b[96];
        for (const SlotInfo &r : rows) {
            std::snprintf(b, sizeof b, "%s0x%llx (class %u, map status %u)", s.empty() ? "" : ", ",
                          (unsigned long long)r.content, r.klass, r.map_status);
            s += b;
        }
        return s;
    };
    log_info("target %s: take-over %d (%llu since start%s): unmapping the stock HMI's %s in slot 0x%llx as the HMI%s%s; "
             "the next no sooner than %g s; ours 0x%llx; slot %s",
             spec.name.c_str(), t.takeovers, (unsigned long long)t.takeovers_total,
             after_lock ? ", the first after a lock, at once" : "", list(unmapped).c_str(),
             (unsigned long long)spec.slot, behind.empty() ? "" : "; left parked, mapped after ours: ",
             list(behind).c_str(), gap / 1000.0, (unsigned long long)spec.scene_id,
             rows_text(spec.slot).c_str());
    for (const SlotInfo &s : unmapped) {
        t.ahead.erase(s.content);   /* mapped again, it is behind ours */
        port_->take_over(spec, s.content);
    }
}

/* Released and asked for again as a loss (settle_loss): a lock keeps the
 * ladder and is waited out; not evidence for the governor, and not a hold's
 * loss (the display took nothing from it). */
void SlotManager::not_mapped(int i, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    const TargetState s = t.status.state;
    log_warn("target %s: the display accepted scene 0x%llx and has not mapped it for %lld ms (target %s, %s); "
             "releasing it and asking again; slot 0x%llx %s",
             spec.name.c_str(), (unsigned long long)spec.scene_id, (long long)(now_ms - t.unmapped_ms),
             target_state_name(s), s == TargetState::Acquiring ? "no map status" : "the slot table reports it unmapped",
             (unsigned long long)spec.slot, rows_text(spec.slot).c_str());
    if (s == TargetState::Acquiring)
        port_->no_answer(spec, now_ms);
    const Holder h = other_holder(i);
    take_down(i, now_ms);
    if (spec.follows.empty()) {   /* as at any release (release()) */
        t.takeovers = 0;
        t.takeover_ms = t.takeover_sent_ms + kTakeOverMs[0];
    }
    if (s == TargetState::Lingering) {
        set(i, TargetState::Idle, Holder::None, "", now_ms);
        return;
    }
    settle_loss(i, h, false, "accepted, not mapped", now_ms, now_ms);
}

void SlotManager::on_refused(uint64_t scene_id, Refusal r, const std::string &why, int64_t now_ms)
{
    int i = by_scene(scene_id);
    if (i < 0 || (t_[i].status.state != TargetState::Acquiring && t_[i].status.state != TargetState::Loading))
        return;
    /* Who holds the slot, read while our scene still counts as ours. */
    Target &t = t_[i];
    const bool loading = t.status.state == TargetState::Loading;
    if (probe_on(i)) {
        /* An unknown slot or scene id is remembered (hud_probe.h). */
        probe_.refusal = r;
        probe_.refusal_why = why;
        probe_.refused = r == Refusal::NoSlot || r == Refusal::UnknownContent;
    }
    /* A map refused with the slot locked: the fetch is kept for the unlock. */
    if (r != Refusal::Busy && lock_trusted(i, now_ms) && keep(i, now_ms))
        return;
    if (t.remap && r != Refusal::Busy && !(r == Refusal::NoSlot && !specs_[i].follows.empty())) {
        log_info("target %s: the re-map of its %s scene 0x%llx refused (%s): released, asked for in full",
                 specs_[i].name.c_str(), t.from_load ? "loaded" : "kept", (unsigned long long)specs_[i].scene_id,
                 why.c_str());
        take_down(i, now_ms);
        set(i, TargetState::Waiting, Holder::None, "refused: " + why, now_ms, now_ms);
        return;
    }
    if (r == Refusal::FetchFailed && now_ms - t.scene_ms <= kFreshSceneMs && t.fresh_retries < kFreshRetries) {
        t.fresh_retries++;
        log_info("target %s: fetch failed %lld ms after its scene was published; asking again in %lld ms (%d of %d)",
                 specs_[i].name.c_str(), (long long)(now_ms - t.scene_ms), (long long)kFreshRetryMs,
                 t.fresh_retries, kFreshRetries);
        take_down(i, now_ms);
        t.fresh_retry = true;
        set(i, TargetState::Waiting, Holder::None, "refused: " + why, now_ms, now_ms + kFreshRetryMs);
        return;
    }
    if (r == Refusal::FetchFailed && t.removed_ms >= 0 && t.last_request_ms - t.removed_ms <= kNotReadyWindowMs &&
        now_ms - t.last_request_ms <= kNotReadyMs && t.not_ready < kNotReadyRetries) {
        t.not_ready++;
        log_info("target %s: fetch failed %lld ms after the request, %lld ms after the display removed the scene: "
                 "not ready; asking again in %lld ms (%d of %d)",
                 specs_[i].name.c_str(), (long long)(now_ms - t.last_request_ms), (long long)(now_ms - t.removed_ms),
                 (long long)kNotReadyRetryMs, t.not_ready, kNotReadyRetries);
        take_down(i, now_ms);
        set(i, TargetState::Waiting, Holder::None, "refused: " + why, now_ms, now_ms + kNotReadyRetryMs);
        return;
    }
    if (r == Refusal::NoSlot && !specs_[i].follows.empty()) {
        log_warn("target %s: refused (%s): not asked for again until cluster-render restarts", specs_[i].name.c_str(),
                 why.c_str());
        take_down(i, now_ms);
        t.refused = true;
        set(i, TargetState::Idle, Holder::None, "refused: " + why, now_ms);
        return;
    }
    /* The display does not know the scene: the id is refused. */
    if (r == Refusal::UnknownContent && fall_back(i, "refused: " + why, now_ms)) {
        wait(i, Holder::None, true, "refused: " + why, now_ms);
        return;
    }
    Holder h = Holder::None;
    if (r == Refusal::Busy) {
        h = other_holder(i);
        if (h == Holder::None)
            h = Holder::Stock;   /* held by someone the table has not named yet */
    }
    take_down(i, now_ms);
    /* A failed fetch of a scene no renderer is subscribed to, while the display holds no other target's fetch: the
     * renderer may have left the participant session (the KOMBI restarting), so it counts as a stall. Another
     * target the display shows, parks or keeps loaded proves the session works; a reconnect would only take that
     * target down. */
    if (r == Refusal::FetchFailed && !subscribed(specs_[i].scene_id) && !other_fetched(i))
        stalled_fetch(i, "fetch failed (" + why + ")", now_ms);
    /* A load waits for no slot: always the ladder. */
    if (!loading && (h == Holder::Foreign || (h == Holder::Stock && !t_[i].contend)))
        wait(i, h, false, "refused: " + why, now_ms);
    else
        wait(i, h, true, "refused: " + why, now_ms);
}

void SlotManager::on_lost(uint64_t scene_id, const std::string &why, int64_t now_ms)
{
    int i = by_scene(scene_id);
    if (i < 0)
        return;
    const TargetState s = t_[i].status.state;
    if (t_[i].loaded) {
        /* Not on screen: no loss of a shown target, no evidence. */
        log_info("target %s: the display dropped its loaded scene 0x%llx (%s): fetched again on the ladder",
                 specs_[i].name.c_str(), (unsigned long long)scene_id, why.c_str());
        take_down(i, now_ms);
        const int ladder = t_[i].ladder;
        wait(i, Holder::None, true, "taken: " + why, now_ms);
        if (locked(i))
            t_[i].ladder = ladder;
        return;
    }
    if (s != TargetState::Shown && s != TargetState::Lingering && s != TargetState::Acquiring &&
        s != TargetState::Parked)
        return;
    /* The slot's lock unmapped it: kept fetched for the unlock (parked, only
     * a contending target, which takes the slot over anyway). */
    if ((s == TargetState::Shown || (s == TargetState::Parked && t_[i].contend)) && lock_trusted(i, now_ms) &&
        keep(i, now_ms))
        return;
    const bool ours_named = named(i);
    const Holder h = other_holder(i);
    take_down(i, now_ms);
    note_loss(i, why.c_str(), now_ms);
    /* A scene removed while shown is evidence for the governor; one lost
     * before it showed is not, and neither is one the display took with a
     * lock (the slot reported disabled: a door-open warning). */
    const bool removal = (s == TargetState::Shown || s == TargetState::Lingering) && !locked(i);
    if (s == TargetState::Lingering) {
        if (h == Holder::None && !ours_named && removal)
            removal_evidence(i, why, now_ms);
        set(i, TargetState::Idle, Holder::None, "", now_ms);
        return;
    }
    if (ours_named) {
        /* The table still names our scene id: a report from before the
         * loss, or someone else's content with that id (0x01000400 is also
         * the HMI's speech dialog). The next report, after our unfetch,
         * tells which; without one in kVerdictMs it was ours. */
        Target &t = t_[i];
        t.verdict = true;
        t.verdict_seq = slots_seq_;
        t.verdict_removal = removal;
        t.lost_ms = now_ms;
        port_->refresh_slots();
        set(i, TargetState::Waiting, Holder::None, "taken: " + why, now_ms, now_ms + kVerdictMs);
        return;
    }
    settle_loss(i, h, removal, "taken: " + why, now_ms, now_ms);
}

bool SlotManager::locked(int i) const
{
    auto d = disabled_.find(specs_[i].slot);
    return d != disabled_.end() && d->second >= 0;
}

bool SlotManager::lock_trusted(int i, int64_t now_ms) const
{
    const bool hold = !specs_[i].follows.empty();
    auto d = disabled_.find(specs_[i].slot);
    return d != disabled_.end() && d->second >= 0 && (hold || now_ms - d->second < kLockTrustMs);
}

bool SlotManager::lock_holds(int i, int64_t now_ms)
{
    if (!lock_trusted(i, now_ms))
        return false;
    const TargetStatus &st = t_[i].status;
    set(i, TargetState::Waiting, st.holder, "slot locked", now_ms,
        st.state == TargetState::Waiting ? st.retry_ms : now_ms);
    return true;
}

void SlotManager::removal_evidence(int i, const std::string &why, int64_t ms)
{
    if (specs_[i].share)
        log_info("target %s: %s (the HUD share's: the upload cap stays)", specs_[i].name.c_str(), why.c_str());
    else if (on_evidence)
        on_evidence(Evidence::Removal, specs_[i].name + ": " + why, ms);
}

/* The ladder and the evidence count from lost_ms, when the scene went. */
void SlotManager::settle_loss(int i, Holder h, bool removal, const std::string &reason, int64_t now_ms,
                              int64_t lost_ms)
{
    Target &t = t_[i];
    const bool by_display = h == Holder::None && removal && !locked(i);
    t.removed_ms = by_display ? lost_ms : -1;
    t.not_ready = 0;
    if (by_display)
        removal_evidence(i, reason, lost_ms);
    if (h == Holder::Foreign || (h == Holder::Stock && !t.contend)) {
        wait(i, h, false, reason, now_ms);
        return;
    }
    const int ladder = t.ladder;
    wait(i, h, true, reason, now_ms, lost_ms, by_display ? kRemovalWaitMs : 0);
    if (locked(i))
        t.ladder = ladder;   /* the display's lock, not a contest for the slot */
}

void SlotManager::on_slots(const std::vector<SlotInfo> &slots, int64_t now_ms)
{
    /* A slot named in the report is replaced by its rows there; one it
     * leaves out keeps its last rows. */
    std::map<uint64_t, std::vector<SlotInfo>> rows;
    for (const SlotInfo &s : slots)
        rows[s.slot].push_back(s);
    /* The boot hold ends with the stock HMI's content mapped: none of our
     * scene ids, which share its range. */
    for (const SlotInfo &s : slots) {
        if (!boot_hold_ || !s.map_status || !stock_scene(s.content))
            continue;
        bool ours = false;
        for (const TargetSpec &spec : specs_)
            ours = ours || s.content == spec.scene_id || s.content == spec.fallback_scene_id;
        if (ours)
            continue;
        boot_hold_ = false;
        log_info("display: the stock HMI's 0x%llx mapped in slot 0x%llx (map status %u) %lld ms after the display "
                 "service came up: requests may go",
                 (unsigned long long)s.content, (unsigned long long)s.slot, s.map_status,
                 (long long)(now_ms - available_since_ms_));
    }
    /* A hold whose slot comes from the table goes to the slot reported_slot
     * names, once the rows are in. */
    std::map<int, std::pair<uint64_t, std::string>> moves;
    for (size_t i = 0; i < specs_.size(); i++) {
        std::string why;
        const uint64_t to = specs_[i].table_slots.empty() ? 0 : reported_slot((int)i, rows, &why);
        if (to && to != specs_[i].slot)
            moves[(int)i] = {to, why};
    }
    /* The stock HMI's content newly parked in a requested take-over target's
     * slot: mapped again behind ours. (target, content, its map status
     * before: -1 not listed) */
    struct Parked {
        int target;
        uint64_t content;
        int was;
    };
    std::vector<Parked> parked;
    for (size_t i = 0; i < specs_.size(); i++) {
        auto now_rows = rows.find(specs_[i].slot);
        if (!specs_[i].take_over_stock || !t_[i].requested || now_rows == rows.end() || moves.count((int)i))
            continue;
        auto old = slots_.find(specs_[i].slot);
        for (const SlotInfo &s : now_rows->second) {
            if (s.map_status != 3 || holder_of(s.content, s.slot) != Holder::Stock)
                continue;
            int was = -1;
            if (old != slots_.end())
                for (const SlotInfo &o : old->second)
                    if (o.content == s.content)
                        was = (int)o.map_status;
            if (was != 3)
                parked.push_back(Parked{(int)i, s.content, was});
        }
    }
    for (auto &kv : rows) {
        std::vector<SlotInfo> &dst = slots_[kv.first];
        bool same = dst.size() == kv.second.size();
        for (size_t k = 0; same && k < dst.size(); k++)
            same = dst[k].status == kv.second[k].status && dst[k].content == kv.second[k].content &&
                   dst[k].klass == kv.second[k].klass && dst[k].map_status == kv.second[k].map_status;
        if (!same)
            status_gen_++;
        dst.swap(kv.second);
    }
    for (const auto &mv : moves)
        move_hold(mv.first, mv.second.first, mv.second.second, now_ms);
    /* A hold's contents ahead of ours: joined while it acquires, left once
     * unmapped or gone. */
    for (size_t i = 0; i < specs_.size(); i++) {
        auto it = slots_.find(specs_[i].slot);
        if (specs_[i].follows.empty() || !t_[i].requested || !rows.count(specs_[i].slot))
            continue;
        if (t_[i].status.state == TargetState::Acquiring)
            note_ahead((int)i);
        for (auto a = t_[i].ahead.begin(); a != t_[i].ahead.end();) {
            bool mapped = false;
            for (const SlotInfo &s : it->second)
                mapped = mapped || (s.content == *a && s.map_status != 0);
            a = mapped ? std::next(a) : t_[i].ahead.erase(a);
        }
    }
    for (const Parked &p : parked)
        log_info("target %s: the stock HMI's 0x%llx is mapped again, parked behind %s (map status 3, was %s); "
                 "ours 0x%llx; slot 0x%llx %s",
                 specs_[p.target].name.c_str(), (unsigned long long)p.content,
                 named(p.target) ? "ours" : "other content",
                 p.was < 0 ? "not listed" : std::to_string(p.was).c_str(),
                 (unsigned long long)specs_[p.target].scene_id, (unsigned long long)specs_[p.target].slot,
                 rows_text(specs_[p.target].slot).c_str());
    std::map<uint64_t, bool> away;
    std::map<uint64_t, int64_t> disabled;
    for (const SlotInfo &s : slots) {
        bool ours = false;
        for (const TargetSpec &spec : specs_)
            ours = ours || (spec.slot == s.slot && spec.scene_id == s.content);
        /* The slot's status is the same in each of its rows; who holds it
         * is the row that is mapped. */
        bool &a = away[s.slot];
        a = a || s.status == 0 || (!ours && (s.map_status == 1 || s.map_status == 2));
        int64_t &d = disabled.emplace(s.slot, -1).first->second;
        if (s.status == 0)
            d = now_ms;
    }
    for (const auto &kv : away)
        away_[kv.first] = kv.second;
    for (const auto &kv : disabled)
        disabled_[kv.first] = kv.second;
    slots_seq_++;
    for (const auto &kv : rows)
        slot_seq_[kv.first] = slots_seq_;
    /* Accepted, not mapped: a parked, shown or lingering target's own row
     * unmapped, none of its rows mapped. A report without its row says
     * nothing. */
    for (size_t i = 0; i < t_.size(); i++) {
        Target &t = t_[i];
        const TargetState s = t.status.state;
        if (!t.requested || !rows.count(specs_[i].slot) ||
            (s != TargetState::Parked && s != TargetState::Shown && s != TargetState::Lingering))
            continue;
        bool listed = false, mapped = false;
        for (const SlotInfo &r : slots_[specs_[i].slot])
            if (r.content == specs_[i].scene_id) {
                listed = true;
                mapped = mapped || r.map_status != 0;
            }
        if (mapped) {
            t.unmapped_ms = -1;
        } else if (listed && (s == TargetState::Shown || t.contend) && s != TargetState::Lingering && locked((int)i) &&
                   keep((int)i, now_ms)) {
            continue;   /* the lock unmapped it with no map status */
        } else if (listed && t.unmapped_ms < 0) {
            t.unmapped_ms = now_ms;
            log_info("target %s: the slot table reports scene 0x%llx unmapped (target %s); asked for again if it "
                     "stays so %lld ms; slot 0x%llx %s",
                     specs_[i].name.c_str(), (unsigned long long)specs_[i].scene_id, target_state_name(s),
                     (long long)kNotMappedMs, (unsigned long long)specs_[i].slot, rows_text(specs_[i].slot).c_str());
        }
    }
    /* Loaded by an unmap: its own row mapped (shown) since then is an unmap
     * the display has not done; one unmapped, or gone, ends the watch. */
    for (size_t i = 0; i < t_.size(); i++) {
        Target &t = t_[i];
        if (!t.loaded || !t.unmapping || !rows.count(specs_[i].slot))
            continue;
        bool mapped = false;
        for (const SlotInfo &r : slots_[specs_[i].slot])
            mapped = mapped || (r.content == specs_[i].scene_id &&
                                (r.map_status == 1 || r.map_status == 2 || (t.reshow && r.map_status == 3)));
        if (!mapped) {
            t.unmapping = false;
            t.still_mapped_ms = -1;
        } else if (t.still_mapped_ms < 0) {
            t.still_mapped_ms = now_ms;
            log_info("target %s: unmapped, and the slot table reports scene 0x%llx mapped; released if it stays so "
                     "%lld ms; slot 0x%llx %s",
                     specs_[i].name.c_str(), (unsigned long long)specs_[i].scene_id, (long long)kNotMappedMs,
                     (unsigned long long)specs_[i].slot, rows_text(specs_[i].slot).c_str());
        }
    }
    /* A kept target's slot reported not locked: its scene mapped again at
     * once, ahead of the stock HMI's. */
    for (size_t i = 0; i < t_.size(); i++) {
        auto d = disabled.find(specs_[i].slot);
        if (t_[i].kept && d != disabled.end() && d->second < 0 && remap_due((int)i, now_ms))
            remap((int)i, now_ms);
    }
    /* A slot that comes back (disabled or held, then free) ends the wait of
     * a target on the ladder: it is asked for at once, not at the next
     * step. Only a slot seen away counts, so a display that drops our scene
     * while reporting the slot free still meets the ladder. */
    for (size_t i = 0; i < t_.size(); i++) {
        Target &t = t_[i];
        TargetStatus &st = t.status;
        if (st.state == TargetState::Parked) {
            const Holder h = other_holder((int)i);
            if (h != st.holder)
                set((int)i, TargetState::Parked, h, parked_reason(h), now_ms);
            continue;
        }
        auto d = disabled.find(specs_[i].slot);
        if (st.state == TargetState::Acquiring && d != disabled.end()) {
            if (d->second >= 0) {
                t.lock_seen = true;
            } else if (t.lock_seen) {
                /* The display never shows a map into a locked slot. */
                log_info("target %s: slot 0x%llx free again, its request from before or during the lock unanswered; "
                         "asking again",
                         specs_[i].name.c_str(), (unsigned long long)specs_[i].slot);
                take_down((int)i, now_ms);
                set((int)i, TargetState::Waiting, Holder::None, "slot free again", now_ms, now_ms);
            }
            continue;
        }
        if (st.state != TargetState::Waiting || st.retry_ms < 0 || t.verdict)
            continue;
        auto a = away.find(specs_[i].slot);
        if (a == away.end())
            continue;
        if (a->second)
            t.slot_away = true;
        const bool lock = disabled[specs_[i].slot] >= 0;
        t.lock_away = t.lock_away || lock;
        /* After a lock, a take-over target takes over the stock content
         * shown there: the slot is back for it once it is not locked. */
        const bool back = !a->second || (specs_[i].take_over_stock && t.lock_away && !lock);
        if (back && t.slot_away && st.retry_ms > now_ms) {
            st.retry_ms = t.removed_ms >= 0 ? std::max(now_ms, t.removed_ms + kRemovalWaitMs) : now_ms;
            t.slot_away = t.lock_away = false;
        }
    }
}

void SlotManager::tick(int64_t now_ms)
{
    if (console_live_since && (console_live_since(now_ms) >= 0) != console_live_) {
        console_live_ = !console_live_;
        if (console_live_)
            log_info("renderer console: live again: a target fetched from now on has its renderer's subscription "
                     "verified");
        else
            log_info("renderer console: quiet (no RAMSES line for a while, or ramses.Client below INFO): shown "
                     "targets are not verified until fetched again while it is live");
    }
    const bool up = port_->available();
    const bool holding = up && boot_holds(now_ms);
    const bool settling = available_since_ms_ >= 0 && (now_ms - available_since_ms_ < kSettleMs || holding);
    settling_ = settling;
    bool poll_slots = false;

    for (size_t k = 0; k < specs_.size(); k++) {
        const int i = (int)k;
        check_alt(i, now_ms);
        Target &t = t_[i];
        const TargetSpec &spec = specs_[i];
        /* HUD probe (above): moving to its slot, nothing else of the target's tick. */
        if (probe_.target == i && probe_.phase != ProbePhase::None && probe_tick(i, up, now_ms))
            continue;
        if (!t.wanted)
            t.stuck = 0;
        if (!t.wanted && !loads(i))
            t.no_fetch = 0;
        if (holding && (t.wanted || loads(i)))
            poll_slots = true;

        /* A scene file came or went: published again, the stale scene
         * shown until then while nothing wants the target (its linger). */
        if (t.scene && (!t.requested || t.wanted) && scenes_->stale(spec)) {
            log_info("target %s: a scene file came or went: its scene goes and is published again", spec.name.c_str());
            if (t.requested || t.kept || t.loaded) {
                loss_hint_ = "scene file changed";
                release(i, now_ms);
            }
            loss_hint_.clear();
            drop_scene(i);
        } else if (t.scene && scenes_->outdated(spec)) {
            if (t.requested) {
                republish(i, now_ms);
            } else {
                if (t.kept) {
                    take_down(i, now_ms);
                    set(i, TargetState::Waiting, Holder::None, "slot locked", now_ms, now_ms);
                } else if (t.loaded) {
                    take_down(i, now_ms);
                    set(i, TargetState::Idle, Holder::None, "", now_ms);
                }
                drop_scene(i);
            }
        }
        const TargetState s = t.status.state;

        if (!up) {
            if (s != TargetState::Idle && s != TargetState::Unavailable) {
                take_down(i, now_ms);
                set(i, t.wanted ? TargetState::Unavailable : TargetState::Idle, Holder::None,
                    t.wanted ? "display service not available" : "", now_ms);
            } else if (s == TargetState::Idle && t.wanted) {
                set(i, TargetState::Unavailable, Holder::None, "display service not available", now_ms);
            } else if (s == TargetState::Unavailable && !t.wanted) {
                set(i, TargetState::Idle, Holder::None, "", now_ms);
            }
            continue;
        }

        /* Stock content shown in a slot the target gives way to (a pop-up,
         * the assisted driving view), or (on such a target) stock content
         * parked behind it while it doesn't contend: out of the display at
         * once and not asked for until it has gone. */
        if (!spec.yield_slots.empty()) {
            if (t.wanted && popup_blocks(i, now_ms)) {
                if (s == TargetState::Acquiring || s == TargetState::Parked || s == TargetState::Shown ||
                    s == TargetState::Lingering || t.kept || (t.loaded && !t.load_done)) {
                    loss_hint_ = "yielded to a pop-up";
                    release(i, now_ms);
                    loss_hint_.clear();
                }
                t.verdict = false;
                if (t.status.state != TargetState::Waiting || t.status.reason != kPopupReason)
                    set(i, TargetState::Waiting, Holder::Stock, kPopupReason, now_ms, -1);
                continue;
            }
            if (s == TargetState::Waiting && t.status.reason == kPopupReason) {
                set(i, TargetState::Idle, Holder::None, "", now_ms);
                continue;
            }
        }

        if ((s == TargetState::Parked || s == TargetState::Shown || s == TargetState::Lingering) &&
            t.unmapped_ms >= 0 && now_ms - t.unmapped_ms >= kNotMappedMs) {
            not_mapped(i, now_ms);
            continue;
        }

        /* Kept through a lock: mapped again once the slot is back, released
         * when nothing wants it or after kKeepMs. */
        if (t.kept) {
            if (!t.wanted && loads(i)) {
                log_info("target %s: not wanted: its kept scene 0x%llx stays fetched while a layer has preload 1",
                         spec.name.c_str(), (unsigned long long)spec.scene_id);
                t.kept = false;
                t.loaded = t.load_done = true;
                set(i, TargetState::Loaded, Holder::None, "", now_ms);
            } else if (!t.wanted) {
                take_down(i, now_ms);
                set(i, TargetState::Idle, Holder::None, "", now_ms);
            } else if (now_ms - t.kept_ms >= kKeepMs) {
                log_info("target %s: slot 0x%llx locked %lld s: its kept scene 0x%llx released; asked for in full once "
                         "the slot is back",
                         spec.name.c_str(), (unsigned long long)spec.slot, (long long)((now_ms - t.kept_ms) / 1000),
                         (unsigned long long)spec.scene_id);
                take_down(i, now_ms);
                set(i, TargetState::Waiting, Holder::None, "slot locked", now_ms, now_ms);
            } else if (remap_due(i, now_ms)) {
                remap(i, now_ms);
            } else if (lock_trusted(i, now_ms)) {
                poll_slots = true;
            }
            continue;
        }
        if (t.loaded) {
            tick_loaded(i, now_ms, &poll_slots);
            continue;
        }

        switch (s) {
        case TargetState::Loading:
        case TargetState::Loaded:   /* its fetch taken down: tick_loaded no more */
        case TargetState::Unavailable:
            set(i, TargetState::Idle, Holder::None, "", now_ms);
            /* fall through - it may be requested at once */
        case TargetState::Idle: {
            if ((!t.wanted && !loads(i)) || settling)
                break;
            if (t.wanted)
                give_way(i, now_ms);
            if (scene_busy(i) || (!t.wanted && scene_wanted(i))) {
                set(i, TargetState::Waiting, Holder::None, "scene id in use by another target", now_ms, now_ms);
                break;
            }
            if (t.wanted && yields(i, now_ms)) {
                poll_slots = true;
                break;
            }
            if (now_ms - t.last_request_ms < gap(i) || !settled(i, now_ms))
                break;
            if (lock_holds(i, now_ms)) {
                poll_slots = true;
                break;
            }
            if (t.wanted)
                acquire(i, now_ms);
            else
                load(i, now_ms);
            break;
        }
        case TargetState::Acquiring:
            if (t.unmapped_ms < 0)
                t.unmapped_ms = port_->accepted_ms(spec);
            if (t.unmapped_ms >= 0 && now_ms - t.unmapped_ms >= kNotMappedMs) {
                not_mapped(i, now_ms);
            } else if (t.unmapped_ms < 0 && now_ms - t.since_ms >= kStartTimeoutMs) {
                const bool accepted = port_->fetch_accepted(spec), stalled = accepted || t.no_fetch > 0;
                port_->no_answer(spec, now_ms);
                take_down(i, now_ms);
                if (stalled)
                    stalled_fetch(i, stall_text(accepted), now_ms);
                wait(i, Holder::None, true, accepted ? "fetch accepted, never completed" : "no answer from the display",
                     now_ms);
            } else if (!probe_on(i)) {
                port_->remind(spec, now_ms);   /* a HUD probe asks S once: no map again (slots.h) */
            }
            break;
        case TargetState::Parked:
            if (!t.wanted) {
                if (!loads(i) || !unmap(i, now_ms))
                    release(i, now_ms);   /* nothing of it is on screen: no linger */
                break;
            }
            poll_slots = true;
            take_over(i, now_ms);
            break;
        case TargetState::Shown:
            if (!t.wanted) {
                set(i, TargetState::Lingering, Holder::Us, "", now_ms);
                break;
            }
            if (now_ms - t.since_ms >= kLadderResetMs)
                t.ladder = 0;
            if (t.takeovers && now_ms - t.since_ms >= kTakeOverSettleMs) {
                t.takeovers = 0;
                t.takeover_ms = t.takeover_sent_ms + kTakeOverMs[0];
            }
            verify(i, now_ms);
            break;
        case TargetState::Lingering:
            if (t.wanted) {
                set(i, TargetState::Shown, Holder::Us, "", now_ms);
                verify(i, now_ms);
            } else if (now_ms - t.since_ms >= spec.linger_ms) {
                if (!loads(i) || !unmap(i, now_ms))
                    release(i, now_ms);
            } else {
                verify(i, now_ms);
            }
            break;
        case TargetState::Waiting: {
            TargetStatus &st = t.status;
            if (t.verdict) {
                if (slots_seq_ == t.verdict_seq && now_ms < st.retry_ms)
                    break;
                const bool reported = slots_seq_ != t.verdict_seq;
                t.verdict = false;
                const Holder h = named(i) ? (reported ? Holder::Stock : Holder::None) : other_holder(i);
                settle_loss(i, h, t.verdict_removal, st.reason, now_ms, t.lost_ms);
                break;
            }
            if (st.retry_ms < 0 && !t.wanted) {
                /* Idle checks the slot table again before any request. */
                set(i, TargetState::Idle, Holder::None, "", now_ms);
                break;
            }
            const int slot = slot_status(spec.slot);
            bool ready;
            if (st.retry_ms >= 0) {
                if (t.wanted && now_ms >= st.retry_ms)
                    give_way(i, now_ms);
                ready = now_ms >= st.retry_ms && !scene_busy(i) && (t.wanted || !loads(i) || !scene_wanted(i));
            } else if (st.holder == Holder::Stock && t.contend) {
                /* A contending layer arrived while yielding: retry on the ladder. */
                wait(i, Holder::Stock, true, st.reason, now_ms);
                ready = false;
            } else {
                ready = slot == 1 || (slot == 2 && other_holder(i) == Holder::None);
                if (!ready)
                    poll_slots = true;
            }
            if (!ready)
                break;
            if (!t.wanted && !loads(i)) {
                set(i, TargetState::Idle, Holder::None, "", now_ms);
                break;
            }
            if (settling || now_ms - t.last_request_ms < gap(i) || !settled(i, now_ms))
                break;
            if ((t.wanted && yields(i, now_ms)) || lock_holds(i, now_ms)) {
                poll_slots = true;
                break;
            }
            if (t.wanted)
                acquire(i, now_ms);
            else
                load(i, now_ms);
            break;
        }
        }
    }

    if (poll_slots && now_ms >= slot_poll_ms_) {
        port_->refresh_slots();
        slot_poll_ms_ = now_ms + kSlotPollMs;
    }
}

int64_t SlotManager::wake_in_ms(int64_t now_ms) const
{
    /* Only timers still ahead: one already due and still pending waits on
     * something else (a busy scene id, the settle time), which is counted
     * on its own or falls to the caller's regular tick. */
    int64_t best = -1;
    auto at = [&](int64_t when) {
        int64_t d = when - now_ms;
        if (d > 0 && (best < 0 || d < best))
            best = d;
    };
    if (available_since_ms_ >= 0) {
        at(available_since_ms_ + kSettleMs);
        if (boot_hold_)
            at(available_since_ms_ + kBootHoldMs);
    }
    if (probe_running()) {
        at(probe_.end_at_ms);
        if (probe_.phase == ProbePhase::Moving) {
            at(probe_.start_ms + kHudProbeEnableMs);
            at(probe_.poll_ms);
        } else if (probe_.phase == ProbePhase::Asking) {
            at(probe_.asking_ms + kHudProbeEnableMs);
            if (probe_.request_ms >= 0)
                at(probe_.request_ms + kStartTimeoutMs);
        }
    }
    for (size_t i = 0; i < specs_.size(); i++) {
        const Target &t = t_[i];
        if (t.kept) {
            at(t.kept_ms + kKeepMs);
            at(t.last_request_ms + kMinRequestGapMs);
            at(slot_poll_ms_);
            continue;
        }
        switch (t.status.state) {
        case TargetState::Acquiring:
            if (port_->accepted_ms(specs_[i]) >= 0)
                at(now_ms + kRemindMs);
            else
                at(t.since_ms + kStartTimeoutMs);
            break;
        case TargetState::Parked:
            if (specs_[i].take_over_stock && t.contend)
                at(t.takeover_ms);
            at(slot_poll_ms_);
            break;
        case TargetState::Lingering: at(t.since_ms + specs_[i].linger_ms); break;
        case TargetState::Loading: at(t.since_ms + kStartTimeoutMs); break;
        case TargetState::Loaded:
            if (t.wanted)
                at(t.last_request_ms + kMinRequestGapMs);
            if (t.still_mapped_ms >= 0)
                at(t.still_mapped_ms + kNotMappedMs);
            break;
        case TargetState::Waiting:
            if (t.status.retry_ms >= 0)
                at(std::max(t.status.retry_ms, t.last_request_ms + gap((int)i)));
            else
                at(slot_poll_ms_);
            break;
        case TargetState::Idle:
            if (t.wanted || loads((int)i))
                at(t.last_request_ms + gap((int)i));
            break;
        case TargetState::Shown:
            if (t.status.rendering == Rendering::Checking)
                at(t.check_ms + kVerifyMs);
            break;
        default:
            break;
        }
        if (t.unmapped_ms >= 0)
            at(t.unmapped_ms + kNotMappedMs);
        if (specs_[i].alt_slot && t.alt_since_ms >= 0)
            at(t.alt_since_ms + kAltMs);
        auto r = released_.find(specs_[i].scene_id);
        if ((t.wanted || loads((int)i)) && r != released_.end() && !settled((int)i, now_ms))
            at(r->second + kConfirmMs);
    }
    return best;
}

bool SlotManager::at_rest() const
{
    if (probe_.phase != ProbePhase::None)
        return false;
    for (size_t i = 0; i < specs_.size(); i++) {
        const Target &t = t_[i];
        if (t.status.state != TargetState::Idle || t.wanted || loads((int)i) || t.requested || t.loaded || t.kept ||
            t.remap || t.unmapped_ms >= 0 || t.verdict || (specs_[i].alt_slot && t.alt_since_ms >= 0))
            return false;
    }
    return true;
}

void SlotManager::verify(int i, int64_t now_ms)
{
    Target &t = t_[i];
    TargetStatus &st = t.status;
    const TargetSpec &spec = specs_[i];
    auto s = subs_.find(spec.scene_id);
    const bool watched = sub_lines_ && watching(t, now_ms);
    const Rendering r =
        subscribed(spec.scene_id) ? Rendering::Verified : watched ? Rendering::Checking : Rendering::Unobservable;
    if (r != st.rendering) {
        if (r == Rendering::Verified) {
            const auto &first = *s->second.begin();
            const int64_t d = t.shown_ms - first.second.since_ms;
            log_info("target %s: rendered: renderer %s subscribed to scene 0x%llx %lld ms %s it was shown",
                     spec.name.c_str(), first.first.c_str(), (unsigned long long)spec.scene_id,
                     (long long)(d >= 0 ? d : -d), d >= 0 ? "before" : "after");
            t.recoveries = 0;
        } else if (r == Rendering::Checking && st.rendering != Rendering::None) {
            t.check_ms = now_ms;
            log_warn("target %s: shown, and its renderer is not subscribed to scene 0x%llx", spec.name.c_str(),
                     (unsigned long long)spec.scene_id);
        } else if (r == Rendering::Unobservable && sub_lines_) {
            log_info("target %s: shown, its renderer's subscription to scene 0x%llx not verified: the RAMSES console "
                     "has not been live since its fetch, so a subscription would not have been read",
                     spec.name.c_str(), (unsigned long long)spec.scene_id);
        } else if (r == Rendering::Unobservable && !unobservable_logged_) {
            unobservable_logged_ = true;
            log_warn("target %s: renderer subscription not observable: no RAMSES subscription line read since "
                     "start; shown targets are not verified",
                     spec.name.c_str());
        }
        st.rendering = r;
        status_gen_++;
    }
    if (r != Rendering::Checking || st.state != TargetState::Shown || now_ms - t.check_ms < kVerifyMs ||
        !spec.follows.empty())
        return;
    /* The display shows the scene, and nothing draws it: out of the slot and
     * back in, at once the first time; the scene stays published. */
    t.recoveries++;
    const std::string reason = "not rendered: the renderer is not subscribed";
    log_warn("target %s: the display reports scene 0x%llx mapped but its renderer is not subscribed (%lld ms); "
             "unmapping, unfetching and asking again%s",
             spec.name.c_str(), (unsigned long long)spec.scene_id, (long long)(now_ms - t.check_ms),
             t.recoveries == 1 ? " at once" : " on the ladder");
    take_down(i, now_ms);
    /* From the second recovery on the publication itself may be what the renderer missed: unpublished, so the
     * next acquire publishes it again (a fresh offer); then, now and again, the framework reconnected */
    if (t.recoveries >= 2)
        drop_scene(i);
    if (t.recoveries % kReconnectAfter == 0)
        reconnect(i, "no renderer subscription through " + std::to_string(t.recoveries) + " recoveries in a row", now_ms);
    if (t.recoveries == 1)
        set(i, TargetState::Waiting, Holder::None, reason, now_ms, now_ms);
    else
        wait(i, Holder::None, true, reason, now_ms);
}

void SlotManager::stalled_fetch(int i, const std::string &what, int64_t now_ms)
{
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    t.no_fetch++;
    /* A load nothing wants never reconnects: the framework serves the
     * shown targets too. */
    if (t.wanted)
        t.stuck++;
    const bool fresh = t.no_fetch >= 2 && t.scene;
    log_warn("INCIDENT target %s stalled: %s, %d in a row; %s; asking again on the ladder", spec.name.c_str(),
             what.c_str(), t.no_fetch,
             fresh ? "republishing its scene: unpublished, published fresh at the next request" : "its scene kept");
    if (fresh)
        drop_scene(i);
    if (t.wanted && t.stuck % kReconnectAfter == 0)
        reconnect(i, std::to_string(t.stuck) + " stalled fetches in a row", now_ms);
}

void SlotManager::reconnect(int i, const std::string &why, int64_t now_ms)
{
    if (!on_renderer_stuck)
        return;
    if (now_ms - reconnect_ms_ < kReconnectGapMs) {
        log_warn("target %s: %s; the RAMSES framework was reconnected %lld s ago: not again before %lld s",
                 specs_[i].name.c_str(), why.c_str(), (long long)((now_ms - reconnect_ms_) / 1000),
                 (long long)(kReconnectGapMs / 1000));
        return;
    }
    reconnect_ms_ = now_ms;
    log_warn("INCIDENT target %s reconnecting the RAMSES framework: %s", specs_[i].name.c_str(), why.c_str());
    on_renderer_stuck(now_ms);
}

bool SlotManager::boot_holds(int64_t now_ms)
{
    if (!boot_hold_ || available_since_ms_ < 0)
        return false;
    if (now_ms - available_since_ms_ < kBootHoldMs)
        return true;
    boot_hold_ = false;
    log_info("display: no stock HMI content mapped %lld s after the display service came up: requests go",
             (long long)(kBootHoldMs / 1000));
    return false;
}

std::string SlotManager::timing(int i, int64_t now_ms) const
{
    const Target &t = t_[i];
    char b[160];
    const TargetState s = t.status.state;
    if (s == TargetState::Shown || s == TargetState::Lingering)
        std::snprintf(b, sizeof b, ", %lld ms after the fetch, %lld ms after the map, target %s",
                      (long long)(now_ms - t.last_request_ms), (long long)(now_ms - t.shown_ms),
                      target_state_name(s));
    else if (t.requested)
        std::snprintf(b, sizeof b, ", %lld ms after the fetch, target %s", (long long)(now_ms - t.last_request_ms),
                      target_state_name(s));
    else
        std::snprintf(b, sizeof b, ", target %s (released)", target_state_name(s));
    return b;
}

void SlotManager::on_subscription(uint64_t scene, bool subscribed, bool unknown, const std::string &guid,
                                  int64_t now_ms)
{
    sub_lines_++;
    status_gen_++;
    const int i = by_published(scene);
    const std::string who = guid.empty() ? std::string("(no guid)") : guid;
    const char *what = subscribed ? "subscribed to" : "unsubscribed from";
    if (unknown || i < 0) {
        log_warn("renderer %s: %s scene 0x%llx, which %s", who.c_str(), what, (unsigned long long)scene,
                 unknown ? "the RAMSES client does not know" : "no target publishes");
        return;
    }
    Subscribers &subs = subs_[scene];
    if (subscribed) {
        Subscriber &sub = subs[who];
        sub.since_ms = now_ms;
        sub.asked = false;
    } else {
        subs.erase(who);
        t_[i].watch_ms = now_ms;
    }
    log_info("renderer %s: %s scene 0x%llx (target %s)%s", who.c_str(), what, (unsigned long long)scene,
             specs_[i].name.c_str(), timing(i, now_ms).c_str());
}

bool SlotManager::watching(const Target &t, int64_t now_ms) const
{
    if (!console_live_since)
        return true;
    const int64_t since = console_live_since(now_ms);
    return since >= 0 && since <= t.watch_ms;
}

void SlotManager::on_renderer_gone(const std::string &guid, int64_t now_ms)
{
    for (auto &kv : subs_)
        if (kv.second.erase(guid)) {
            status_gen_++;
            const int i = by_published(kv.first);
            if (i >= 0)
                t_[i].watch_ms = now_ms;
            log_warn("renderer %s: gone, and with it its subscription to scene 0x%llx%s", guid.c_str(),
                     (unsigned long long)kv.first, i >= 0 ? timing(i, now_ms).c_str() : "");
        }
}

void SlotManager::on_resource_request(const std::string &guid, unsigned resources, int64_t now_ms)
{
    for (auto &kv : subs_) {
        auto sub = kv.second.find(guid);
        if (sub == kv.second.end() || sub->second.asked)
            continue;
        sub->second.asked = true;
        const int i = by_published(kv.first);
        log_info("renderer %s: requested %u resources, the first request since it subscribed to scene 0x%llx %lld ms "
                 "ago%s",
                 guid.c_str(), resources, (unsigned long long)kv.first, (long long)(now_ms - sub->second.since_ms),
                 i >= 0 ? timing(i, now_ms).c_str() : "");
    }
}

std::string SlotManager::rendering_text(int i, int64_t now_ms) const
{
    const Target &t = t_[i];
    char b[160];
    switch (t.status.rendering) {
    case Rendering::Verified: {
        auto s = subs_.find(specs_[i].scene_id);
        if (s == subs_.end() || s->second.empty())
            return "rendered";
        const auto &first = *s->second.begin();
        std::snprintf(b, sizeof b, "rendered: renderer %s subscribed for %lld s", first.first.c_str(),
                      (long long)((now_ms - first.second.since_ms) / 1000));
        return b;
    }
    case Rendering::Checking:
        std::snprintf(b, sizeof b, "renderer not subscribed for %lld ms", (long long)(now_ms - t.check_ms));
        return b;
    case Rendering::Unobservable: return "renderer subscription not observable";
    default:
        return t.kept     ? "scene kept fetched through the slot's lock"
               : t.loaded ? "scene fetched, not mapped (preload)"
               : t.scene && !t.requested ? "scene published"
                                         : "";
    }
}

std::string SlotManager::rendering_state(int i) const
{
    const Target &t = t_[i];
    switch (t.status.rendering) {
    case Rendering::Verified: {
        auto s = subs_.find(specs_[i].scene_id);
        return (s == subs_.end() || s->second.empty()) ? "rendered"
                                                       : "rendered:" + s->second.begin()->first;
    }
    case Rendering::Checking: return "checking";
    case Rendering::Unobservable: return "unobservable";
    default:
        return t.kept ? "kept" : t.loaded ? "loaded" : t.scene && !t.requested ? "published" : "";
    }
}

std::string SlotManager::renderer_text(int64_t now_ms) const
{
    std::string console = console_text ? "renderer console: " + console_text(now_ms) + "\n" : std::string();
    if (console_live_since) {
        const int64_t since = console_live_since(now_ms);
        console += since < 0 ? "renderer console: quiet: a missing subscription is not counted\n"
                             : "renderer console: live for " + std::to_string((now_ms - since) / 1000) + " s\n";
    }
    if (!sub_lines_)
        return "renderer: subscription not observable: no RAMSES subscription line read since start\n" + console;
    return "renderer: " + std::to_string(sub_lines_) + " subscription lines read since start\n" + console;
}

std::string SlotManager::renderer_state(int64_t now_ms) const
{
    std::string s = std::to_string(sub_lines_);
    if (console_live_since)
        s += console_live_since(now_ms) < 0 ? "|quiet" : "|live";
    return s + "\n";
}


/* ---- HUD probe (slots.h) ---- */

namespace {

std::string hex(uint64_t v)
{
    char b[24];
    std::snprintf(b, sizeof b, "0x%llx", (unsigned long long)v);
    return b;
}

const char *phase_name(int phase)
{
    static const char *const names[] = {"none", "moving", "asking", "shown", "returning"};
    return phase >= 0 && phase < 5 ? names[phase] : "?";
}

}  // namespace

void SlotManager::set_hud_probe(const HudProbeConfig &cfg)
{
    probe_cfg_ = cfg;
    status_gen_++;
    if (!cfg.idrive7 || index("hud") < 0)
        return;
    if (!cfg.enabled) {
        log_info("hud probe: off (hud_probe 0 in the settings)");
        return;
    }
    std::vector<HudProbeEntry> unfinished;
    probe_mem_.load(cfg.memory_path, &unfinished);
    for (const HudProbeEntry &e : unfinished)
        log_warn("hud probe: denied from now on: %s", e.text().c_str());
    size_t denials = 0;
    for (const HudProbeEntry &e : probe_mem_.entries())
        denials += !e.run;
    if (probe_mem_.broken().empty())
        log_info("hud probe: on; %s: %zu denied", cfg.memory_path.c_str(), denials);
}

std::string SlotManager::hud_probe_off() const
{
    if (!probe_cfg_.idrive7)
        return "hud probes are iDrive 7's";
    if (!probe_cfg_.enabled)
        return "hud_probe is 0 in the settings";
    if (index("hud") < 0)
        return "no hud target";
    if (!probe_cfg_.range)
        return "no HUD slots to probe";
    if (!probe_off_.empty())
        return "hud probes are off until cluster-render restarts: " + probe_off_;
    if (probes_ >= kHudProbeMaxPerStart)
        return "hud probes are off until cluster-render restarts: " + std::to_string(kHudProbeMaxPerStart) +
               " since it started";
    return probe_mem_.broken();
}

std::string SlotManager::hud_probe_range_text() const
{
    const int i = index("hud");
    if (i < 0 || !probe_cfg_.range || specs_[i].alt_slot || !hud_probe_off().empty())
        return "";
    uint64_t first = 0, last = 0;
    if (!probe_cfg_.range(probe_on(i) ? probe_.own_slot : specs_[i].slot, &first, &last))
        return "";
    return hex(first) + "-" + hex(last);
}

const SlotInfo *SlotManager::probe_other_row(uint64_t slot, uint64_t leaving) const
{
    auto it = slots_.find(slot);
    if (it == slots_.end())
        return nullptr;
    for (const SlotInfo &r : it->second)
        if (r.content && r.content != leaving && r.map_status >= 1 && r.map_status <= 3 &&
            holder_of(r.content, r.slot) != Holder::Us)
            return &r;
    return nullptr;
}

bool SlotManager::probe_lists(uint64_t slot, uint64_t content) const
{
    auto it = slots_.find(slot);
    if (it == slots_.end())
        return false;
    for (const SlotInfo &r : it->second)
        if (r.content == content && r.map_status >= 1 && r.map_status <= 3)
            return true;
    return false;
}

int SlotManager::probe_scene_user(int i, uint64_t scene_id) const
{
    for (size_t j = 0; j < specs_.size(); j++)
        if ((int)j != i && specs_[j].scene_id == scene_id &&
            (t_[j].wanted || t_[j].requested || t_[j].kept || t_[j].loaded))
            return (int)j;
    return -1;
}

std::string SlotManager::probe_rows() const
{
    std::string s;
    for (const auto &kv : slots_) {
        if (kv.first < probe_.first || kv.first > probe_.last || kv.second.empty())
            continue;
        s += (s.empty() ? "" : "; ") + std::string("slot ") + hex(kv.first) + " " + rows_text(kv.first);
    }
    return s.empty() ? "no slot of " + hex(probe_.first) + "-" + hex(probe_.last) + " reported" : s;
}

void SlotManager::probe_clear(int i)
{
    Target &t = t_[i];
    t.verdict = false;
    t.removed_ms = -1;
    t.not_ready = 0;
    t.slot_away = t.lock_away = t.lock_seen = t.lost_parked = false;
    t.ahead.clear();
    t.fresh_retry = false;
    t.unmapped_ms = -1;
    t.ladder = 0;
}

bool SlotManager::start_hud_probe(const HudProbeAsk &ask, int64_t now_ms, std::string *why)
{
    char b[300];
    const std::string off = hud_probe_off();
    if (!off.empty()) {
        *why = off;
        return false;
    }
    if (probe_running()) {
        *why = "a probe of " + (probe_.app.empty() ? std::string("?") : probe_.app) + " runs";
        return false;
    }
    if (ask.ms < kHudProbeMinMs || ask.ms > kHudProbeMaxMs) {
        *why = "ms is a whole number from 1000 to 15000";
        return false;
    }
    if (!port_->available()) {
        *why = "the display service is not up";
        return false;
    }
    /* A display loss counts as the last probe's for kHudProbeLossMs after
     * it (probe_loss_until): never two probes in that window. */
    if (probe_.ended_ms >= 0 && now_ms - probe_.ended_ms < kHudProbeLossMs) {
        *why = "the last hud probe ended less than " + std::to_string((long long)kHudProbeLossMs) + " ms ago";
        return false;
    }
    if (silent_ms_ >= 0 && now_ms - silent_ms_ < kHudProbeLossMs) {
        *why = silent_why_ + " less than " + std::to_string((long long)kHudProbeLossMs) + " ms ago";
        return false;
    }
    const int i = index("hud");
    Target &t = t_[i];
    TargetSpec &spec = specs_[i];
    const TargetState st = t.status.state;
    if (st != TargetState::Shown) {
        *why = std::string("target hud is not shown (") + target_state_name(st) + ")";
        return false;
    }
    if (t.popup_ms >= 0) {
        *why = "target hud gives way to a stock pop-up";
        return false;
    }
    if (now_ms - t.since_ms < kHudProbeSettleMs) {
        *why = "target hud is shown since less than " + std::to_string((long long)kHudProbeSettleMs) + " ms";
        return false;
    }
    if (spec.alt_slot) {
        *why = "target hud is still finding its slot (hud_slot = auto)";
        return false;
    }
    if (spec.take_over_stock || !spec.follows.empty()) {
        *why = "target hud takes slots over from the stock HMI";
        return false;
    }
    uint64_t first = 0, last = 0;
    if (!probe_cfg_.range(spec.slot, &first, &last)) {
        *why = "target hud's slot " + hex(spec.slot) + " is in no HUD's slots";
        return false;
    }
    const uint64_t S = ask.slot, Z = ask.scene ? ask.scene : spec.scene_id;
    if (S < first || S > last) {
        *why = "slot " + hex(S) + " is outside the HUD's slots " + hex(first) + "-" + hex(last);
        return false;
    }
    auto listed = slots_.find(S);
    if (listed == slots_.end() || listed->second.empty()) {
        *why = "slot " + hex(S) + " is not in the latest slot table";
        return false;
    }
    if (const SlotInfo *r = probe_other_row(S)) {
        std::snprintf(b, sizeof b, "slot 0x%llx shows 0x%llx (%s): not probed while it does", (unsigned long long)S,
                      (unsigned long long)r->content, holder_name(holder_of(r->content, r->slot)));
        *why = b;
        return false;
    }
    if (std::find(probe_cfg_.allowed.begin(), probe_cfg_.allowed.end(), Z) == probe_cfg_.allowed.end()) {
        *why = "scene " + hex(Z) + " is not in scene_ids_allowed";
        return false;
    }
    const int user = probe_scene_user(i, Z);
    if (user >= 0) {
        *why = "scene " + hex(Z) + " is target " + specs_[user].name + "'s, which is in use";
        return false;
    }
    if (unknown_ids_.count(Z)) {
        *why = "scene " + hex(Z) + " was refused as unknown by the display (a target fell back from it)";
        return false;
    }
    if (S == spec.slot && Z == spec.scene_id) {
        *why = "slot " + hex(S) + " and scene " + hex(Z) + " are hud's own";
        return false;
    }
    if (const HudProbeEntry *e = probe_mem_.denied(S, Z)) {
        *why = "denied: " + e->text() + " (hud-probe.txt)";
        return false;
    }
    if (!probe_mem_.run(S, Z)) {
        *why = probe_mem_.broken();
        return false;
    }

    HudProbe p;
    p.phase = ProbePhase::Moving;
    p.seq = ++probe_seq_;
    p.target = i;
    p.owner = ask.owner;
    p.id = ask.id;
    p.app = ask.app;
    p.slot = S;
    p.scene = Z;
    p.own_slot = spec.slot;
    p.own_scene = spec.scene_id;
    p.own_yield = spec.yield_slots;
    p.first = first;
    p.last = last;
    p.ms = ask.ms;
    p.start_ms = now_ms;
    p.end_at_ms = now_ms + ask.ms;
    probe_ = p;
    probes_++;
    log_info("hud probe %llu: client %llu (%s): slot 0x%llx scene 0x%llx for %lld ms, from slot 0x%llx scene 0x%llx; %s",
             (unsigned long long)p.seq, (unsigned long long)p.owner, p.app.empty() ? "?" : p.app.c_str(),
             (unsigned long long)S, (unsigned long long)Z, (long long)ask.ms, (unsigned long long)p.own_slot,
             (unsigned long long)p.own_scene, probe_rows().c_str());
    /* Out of its own slot at once: no linger, no fade (the compositor sees
     * it not on screen). The scene goes when its id changes. */
    quiet_ = true;
    take_down(i, now_ms);
    if (Z != p.own_scene)
        drop_scene(i);
    spec.slot = S;
    spec.scene_id = Z;
    spec.yield_slots.clear();
    for (uint64_t y : p.own_yield)
        if (y != S)
            spec.yield_slots.push_back(y);
    probe_clear(i);
    set(i, TargetState::Waiting, Holder::None, "probe: waiting for slot " + hex(S), now_ms, -1);
    quiet_ = false;
    probe_.release_seq = slots_seq_;
    probe_.poll_ms = now_ms + kHudProbePollMs;
    status_gen_++;
    port_->refresh_slots();
    probe_event("moving", now_ms);
    return true;
}

void SlotManager::end_hud_probe(const std::string &why, int64_t now_ms, uint64_t owner, int64_t id)
{
    if (!probe_running() || (owner && owner != probe_.owner) || (id >= 0 && (uint64_t)id != probe_.id))
        return;
    probe_end(probe_.shown_at_ms >= 0 ? "cut_short" : "not_shown", why, now_ms);
}

bool SlotManager::probe_tick(int i, bool up, int64_t now_ms)
{
    HudProbe &p = probe_;
    Target &t = t_[i];
    const TargetSpec &spec = specs_[i];
    const TargetState s = t.status.state;
    char b[300];
    if (p.phase == ProbePhase::Returning) {
        if (s == TargetState::Shown && spec.slot == p.own_slot) {
            log_info("hud probe %llu: back in slot 0x%llx after %lld ms", (unsigned long long)p.seq,
                     (unsigned long long)p.own_slot, (long long)(now_ms - p.ended_ms));
            probe_event("back", now_ms);
            p.phase = ProbePhase::None;
            status_gen_++;
        } else if (!t.wanted && (s == TargetState::Idle || s == TargetState::Unavailable)) {
            log_info("hud probe %llu: not back in slot 0x%llx: no layer wants target hud", (unsigned long long)p.seq,
                     (unsigned long long)p.own_slot);
            p.phase = ProbePhase::None;
            status_gen_++;
        }
        return false;
    }
    if (!up) {
        probe_display_gone(now_ms);
        return false;
    }
    /* The probe always gives way: no contend, no yield 0. */
    t.contend = false;
    t.yield = true;
    const bool shown = p.shown_at_ms >= 0;
    const char *cut = shown ? "cut_short" : "not_shown";
    if (p.phase == ProbePhase::Shown && s == TargetState::Shown) {
        p.shown_ms = now_ms - p.shown_at_ms;
        if (t.status.rendering != Rendering::None)
            p.rendering = t.status.rendering;
        p.verified = p.verified || t.status.rendering == Rendering::Verified;
    }
    if (!t.wanted) {
        probe_end(cut, "no layer wants target hud any more", now_ms);
        return false;
    }
    if (now_ms >= p.end_at_ms) {
        std::snprintf(b, sizeof b, "its %lld ms are over", (long long)p.ms);
        probe_end(p.phase == ProbePhase::Shown && s == TargetState::Shown ? "shown" : cut, b, now_ms);
        return false;
    }
    const int user = probe_scene_user(i, p.scene);
    if (user >= 0) {
        probe_end(cut, "scene " + hex(p.scene) + " is wanted by target " + specs_[user].name, now_ms);
        return false;
    }
    /* Content not ours in S, while it moves (from a report since hud's
     * release: an older one may still list hud's own row there) or is
     * shown; while it is asked for, the display's answer says it
     * (parked, refused). Another scene in hud's own slot: a table may
     * still list hud's own scene there after the release (the display's
     * answer comes before the unmap reaches the cluster); that is hud's own
     * leaving, not stock content, until its release has settled and a
     * table asked for after that still lists it. */
    auto seq = slot_seq_.find(p.slot);
    const bool fresh = seq != slot_seq_.end() && seq->second > p.release_seq;
    bool own_settled = false, leaving = false;
    if (p.phase == ProbePhase::Moving) {
        /* hud's own release settled too (its scene id may differ from Z) */
        TargetSpec own = spec;
        own.slot = p.own_slot;
        own.scene_id = p.own_scene;
        auto rel = released_.find(p.own_scene);
        own_settled = rel == released_.end() || now_ms - rel->second >= kConfirmMs ||
                      (port_->confirmed(own) && !subscribed(p.own_scene));
        if (p.slot == p.own_slot && fresh && probe_lists(p.slot, p.own_scene)) {
            if (own_settled && p.settled_seq < 0) {
                /* a table of after the release's settling, at once */
                p.settled_seq = (int64_t)slots_seq_;
                port_->refresh_slots();
                p.poll_ms = now_ms + kHudProbePollMs;
            }
            leaving = !own_settled || (int64_t)seq->second <= p.settled_seq;
            if (leaving && !p.leaving_logged) {
                p.leaving_logged = true;
                log_info("hud probe %llu: slot 0x%llx still lists hud's own scene 0x%llx: waiting for it to leave",
                         (unsigned long long)p.seq, (unsigned long long)p.slot, (unsigned long long)p.own_scene);
            }
        }
    }
    if ((p.phase == ProbePhase::Moving && fresh) || p.phase == ProbePhase::Shown)
        if (const SlotInfo *r = probe_other_row(p.slot, leaving ? p.own_scene : 0)) {
            std::snprintf(b, sizeof b, "slot 0x%llx shows 0x%llx (%s)", (unsigned long long)p.slot,
                          (unsigned long long)r->content, holder_name(holder_of(r->content, r->slot)));
            probe_end(cut, b, now_ms);
            return false;
        }
    switch (p.phase) {
    case ProbePhase::Moving: {
        if (popup_blocks(i, now_ms)) {
            probe_end("not_shown", "target hud gives way to a stock pop-up", now_ms);
            return false;
        }
        const int st = slot_status(p.slot);
        if (fresh && !leaving && (st == 1 || st == 2) && own_settled && settled(i, now_ms)) {
            p.phase = ProbePhase::Asking;
            p.asking_ms = now_ms;
            log_info("hud probe %llu: slot 0x%llx reported status %d after %lld ms: asking", (unsigned long long)p.seq,
                     (unsigned long long)p.slot, st, (long long)(now_ms - p.start_ms));
            quiet_ = true;
            set(i, TargetState::Idle, Holder::None, "", now_ms);
            quiet_ = false;
            status_gen_++;
            probe_event("asking", now_ms);
            return false;   /* the usual Idle path asks for it */
        }
        if (now_ms - p.start_ms >= kHudProbeEnableMs) {
            if (leaving)
                std::snprintf(b, sizeof b, "slot 0x%llx still shows 0x%llx (hud's own, leaving) after %lld ms",
                              (unsigned long long)p.slot, (unsigned long long)p.own_scene, (long long)kHudProbeEnableMs);
            else if (fresh)
                std::snprintf(b, sizeof b, "slot 0x%llx not enabled within %lld ms (status %d)", (unsigned long long)p.slot,
                              (long long)kHudProbeEnableMs, st);
            else
                std::snprintf(b, sizeof b, "slot 0x%llx not enabled within %lld ms (no slot table since the release)",
                              (unsigned long long)p.slot, (long long)kHudProbeEnableMs);
            probe_end("not_shown", b, now_ms);
            return false;
        }
        if (now_ms >= p.poll_ms) {
            port_->refresh_slots();
            p.poll_ms = now_ms + kHudProbePollMs;
        }
        return true;
    }
    case ProbePhase::Asking:
        if (s == TargetState::Acquiring) {
            if (p.request_ms >= 0 && now_ms - p.request_ms >= kStartTimeoutMs) {
                std::snprintf(b, sizeof b, "not shown %lld ms after the request", (long long)kStartTimeoutMs);
                probe_end("not_shown", b, now_ms);
            }
            return false;
        }
        if (s == TargetState::Idle && p.request_ms < 0) {
            if (now_ms - p.asking_ms >= kHudProbeEnableMs) {
                std::snprintf(b, sizeof b, "not asked for within %lld ms", (long long)kHudProbeEnableMs);
                probe_end("not_shown", b, now_ms);
            }
            return false;
        }
        if (s == TargetState::Shown)
            return false;
        break;
    case ProbePhase::Shown:
        if (s == TargetState::Shown) {
            if (slot_status(p.slot) == 0) {
                probe_end("cut_short", "slot " + hex(p.slot) + " reported disabled", now_ms);
                return false;
            }
            return false;
        }
        break;
    default:
        return false;
    }
    /* Asked for or shown, and then anything but Acquiring or Shown: the
     * probe ends with the state's reason (refused, parked, no answer,
     * slot locked, given way, not rendered). */
    std::string why = t.status.reason;
    if (why == kPopupReason)
        why = "target hud gives way to a stock pop-up";
    else if (why.empty())
        why = s == TargetState::Idle ? std::string("released") : std::string(target_state_name(s));
    probe_end(cut, why, now_ms);
    return false;
}

void SlotManager::probe_end(const char *result, const std::string &why, int64_t now_ms)
{
    HudProbe &p = probe_;
    const int i = p.target;
    Target &t = t_[i];
    TargetSpec &spec = specs_[i];
    if (p.phase == ProbePhase::Shown && t.status.state == TargetState::Shown) {
        p.shown_ms = now_ms - p.shown_at_ms;
        p.verified = p.verified || t.status.rendering == Rendering::Verified;
        if (t.status.rendering != Rendering::None)
            p.rendering = t.status.rendering;
    }
    /* A loss in S whose line waited for the table's verdict: logged now. */
    if (t.verdict && t.incident_ms >= 0 && !t.incident_logged)
        log_incident(i, t.status.state, t.status.holder, t.status.reason);
    quiet_ = true;
    if (t.requested || t.kept || t.loaded)
        take_down(i, now_ms);
    if (spec.scene_id != p.own_scene)
        drop_scene(i);
    spec.slot = p.own_slot;
    spec.scene_id = p.own_scene;
    spec.yield_slots = p.own_yield;
    probe_clear(i);
    t.status.rendering = Rendering::None;
    set(i, TargetState::Idle, Holder::None, "", now_ms);
    quiet_ = false;
    std::vector<HudProbeEntry> deny;
    if (p.refused) {
        HudProbeEntry e;
        e.slot = p.refusal == Refusal::NoSlot ? p.slot : 0;
        e.scene = p.refusal == Refusal::UnknownContent ? p.scene : 0;
        e.why = std::string(p.refusal == Refusal::NoSlot ? "the display does not know slot " + hex(p.slot)
                                                          : "the display does not know scene " + hex(p.scene)) +
                ": " + p.refusal_why;
        deny.push_back(e);
        log_warn("hud probe %llu: denied from now on: %s", (unsigned long long)p.seq, e.text().c_str());
        p.refused = false;   /* remembered once (probe_display_gone after the end) */
    }
    probe_mem_.finish(deny);
    p.phase = ProbePhase::Returning;
    p.result = result;
    p.reason = why;
    p.ended_ms = now_ms;
    status_gen_++;
    port_->refresh_slots();
    log_info("hud probe %llu: ended (%s): %s; shown %lld ms; back to slot 0x%llx scene 0x%llx; %s",
             (unsigned long long)p.seq, result, why.c_str(), (long long)p.shown_ms, (unsigned long long)p.own_slot,
             (unsigned long long)p.own_scene, probe_rows().c_str());
    probe_event("ended", now_ms);
}

int64_t SlotManager::probe_loss_until() const
{
    const HudProbe &p = probe_;
    if (!p.seq || p.gone || p.request_ms < 0)
        return -1;
    return std::max(p.request_ms, std::max(p.ended_ms, p.silent_ms)) + kHudProbeLossMs;
}

void SlotManager::probe_display_gone(int64_t now_ms)
{
    HudProbe &p = probe_;
    const bool running = probe_running();
    if (!p.seq || p.gone || (!running && now_ms > probe_loss_until()))
        return;
    char b[300];
    int n = 0;
    if (p.request_ms >= 0)
        n = std::snprintf(b, sizeof b, "display service gone %lld ms after asking for slot 0x%llx scene 0x%llx",
                          (long long)(now_ms - p.request_ms), (unsigned long long)p.slot, (unsigned long long)p.scene);
    else
        n = std::snprintf(b, sizeof b,
                          "display service gone %lld ms after the probe began, before asking for slot 0x%llx scene 0x%llx",
                          (long long)(now_ms - p.start_ms), (unsigned long long)p.slot, (unsigned long long)p.scene);
    if (!running && n > 0 && n < (int)sizeof b)
        n += std::snprintf(b + n, sizeof b - n, ", %lld ms after it ended", (long long)(now_ms - p.ended_ms));
    if (p.silent_ms >= 0 && n > 0 && n < (int)sizeof b)
        std::snprintf(b + n, sizeof b - n, ", %lld ms after the heartbeat replies stopped",
                      (long long)(now_ms - p.silent_ms));
    log_warn("INCIDENT hud probe %llu: %s; denied; hud probes off until cluster-render restarts",
             (unsigned long long)p.seq, b);
    probe_off_ = "hud probe " + std::to_string((unsigned long long)p.seq) + ": " + b;
    std::vector<HudProbeEntry> deny;
    HudProbeEntry e;
    e.slot = p.slot;
    e.scene = p.scene;
    e.why = b;
    deny.push_back(e);
    if (p.refused) {
        HudProbeEntry r;
        r.slot = p.refusal == Refusal::NoSlot ? p.slot : 0;
        r.scene = p.refusal == Refusal::UnknownContent ? p.scene : 0;
        r.why = "refused: " + p.refusal_why;
        deny.push_back(r);
        p.refused = false;
    }
    for (const HudProbeEntry &d : deny)
        log_warn("hud probe %llu: denied from now on: %s", (unsigned long long)p.seq, d.text().c_str());
    if (running) {
        /* Nothing to send: the display is gone, with every mapping. */
        const int i = p.target;
        Target &t = t_[i];
        TargetSpec &spec = specs_[i];
        if (p.phase == ProbePhase::Shown && t.status.state == TargetState::Shown)
            p.shown_ms = now_ms - p.shown_at_ms;
        if (spec.scene_id != p.own_scene)
            drop_scene(i);
        spec.slot = p.own_slot;
        spec.scene_id = p.own_scene;
        spec.yield_slots = p.own_yield;
        probe_clear(i);
        p.phase = ProbePhase::Returning;
        p.result = "display_gone";
        p.reason = b;
        p.ended_ms = now_ms;
        log_info("hud probe %llu: ended (display_gone): %s; shown %lld ms; back to slot 0x%llx scene 0x%llx",
                 (unsigned long long)p.seq, b, (long long)p.shown_ms, (unsigned long long)p.own_slot,
                 (unsigned long long)p.own_scene);
        probe_event("ended", now_ms);
    } else {
        /* It had ended (its own ended step told): the owner is told again,
         * display_gone, so an app stops its run (PROTOCOL.md). */
        log_info("hud probe %llu: ended (display_gone): %s; it had ended (%s): %s", (unsigned long long)p.seq, b,
                 p.result.c_str(), p.reason.c_str());
        p.result = "display_gone";
        p.reason = b;
        probe_event("ended", now_ms);
    }
    probe_mem_.finish(deny);
    p.gone = true;   /* one loss, counted once */
    status_gen_++;
}

void SlotManager::probe_event(const char *state, int64_t now_ms)
{
    const HudProbe &p = probe_;
    HudProbeEvent e;
    e.owner = p.owner;
    e.id = p.id;
    e.seq = p.seq;
    e.slot = p.slot;
    e.scene = p.scene;
    e.from = p.own_slot;
    e.state = state;
    e.left_ms = probe_running() ? std::max<int64_t>(0, p.end_at_ms - now_ms) : 0;
    const std::string st = state;
    if (st == "shown")
        e.rendering = p.rendering;
    if (st == "ended") {
        e.rendering = p.verified ? Rendering::Verified : p.rendering;
        e.result = p.result;
        e.reason = p.reason;
        e.shown_ms = p.shown_ms;
    }
    e.rows = probe_rows();
    if (probe_events_.size() < 64)
        probe_events_.push_back(e);
}

std::vector<HudProbeEvent> SlotManager::take_hud_probe_events()
{
    std::vector<HudProbeEvent> out;
    out.swap(probe_events_);
    return out;
}

std::string SlotManager::hud_probe_note(int target, int64_t now_ms, bool live) const
{
    if (!probe_on(target))
        return "";
    char b[96];
    if (live)
        std::snprintf(b, sizeof b, " (probe %llu: own slot 0x%llx, ends in %.1f s)", (unsigned long long)probe_.seq,
                      (unsigned long long)probe_.own_slot, std::max<int64_t>(0, probe_.end_at_ms - now_ms) / 1000.0);
    else
        std::snprintf(b, sizeof b, " (probe %llu: own slot 0x%llx)", (unsigned long long)probe_.seq,
                      (unsigned long long)probe_.own_slot);
    return b;
}

std::string SlotManager::hud_probe_text(int64_t now_ms, bool live) const
{
    std::string s;
    if (!probe_cfg_.idrive7 || index("hud") < 0)
        return s;
    const std::string off = hud_probe_off();
    const std::string range = hud_probe_range_text();
    if (!off.empty())
        s += "hud probe: off: " + off + "\n";
    else if (!range.empty())
        s += "hud probe: on, slots " + range + "\n";   /* the hello's hud_probe_range, live */
    const HudProbe &p = probe_;
    char b[512];
    if (probe_running()) {
        char left[40] = "";
        if (live)
            std::snprintf(left, sizeof left, ", ends in %.1f s", std::max<int64_t>(0, p.end_at_ms - now_ms) / 1000.0);
        std::snprintf(b, sizeof b, "hud probe %llu: slot 0x%llx scene 0x%llx for client %llu (%s), %s%s\n",
                      (unsigned long long)p.seq, (unsigned long long)p.slot, (unsigned long long)p.scene,
                      (unsigned long long)p.owner, p.app.empty() ? "?" : p.app.c_str(), phase_name((int)p.phase), left);
        s += b;
    } else if (p.seq) {
        std::snprintf(b, sizeof b, "hud probe %llu: ended (%s): %.200s; shown %lld ms in slot 0x%llx scene 0x%llx%s\n",
                      (unsigned long long)p.seq, p.result.c_str(), p.reason.c_str(), (long long)p.shown_ms,
                      (unsigned long long)p.slot, (unsigned long long)p.scene,
                      p.phase == ProbePhase::Returning ? "; returning" : "");
        s += b;
    }
    for (const HudProbeEntry &e : probe_mem_.entries())
        if (!e.run)
            s += "hud probe denied: " + e.text() + "\n";
    return s;
}

}  // namespace crs
