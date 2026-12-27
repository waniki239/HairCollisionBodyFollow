// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: everything HCBF remembers about one actor.
// Included by main.cpp inside its private namespace.
//
// Track() is the actor the current thread works for. It is the player unless a TrackScope says otherwise, so callbacks from
// FSMP and Papyrus always mean the player. Tracks are owned by the UI-task thread; a worker holds a reference to its track
// and only uses it to log and to clear the "job active" flags.

    struct RebuildTarget {
        std::uint64_t id{};
        RE::NiPointer<RE::BSGeometry> geometry;
        RE::NiPointer<RE::NiSkinInstance> skin;
        RE::NiPointer<RE::NiSkinPartition> authored;  // as loaded; possibly shared with other actors
        RE::NiPointer<RE::NiSkinPartition> deformed;  // private copy, created on the first write
        std::shared_ptr<const FsmpBaselineCapture> capture;  // authored positions, in Body coordinates
        std::vector<Vec3> written;                           // positions the mesh holds now
        std::uint64_t appliedRevision{0};
        std::uint64_t appliedArmorRevision{0};
        // Set when the mesh is authored in other coordinates than the Body. `written` stays in the mesh's own coordinates,
        // `capture` and every mapping are in the Body's.
        std::optional<RE::NiTransform> meshToBody;
        const void* dynamicData{};  // BSDynamicTriShape position buffer; null for a plain BSTriShape
        bool verifyPending{false};  // set after a write, until one later check has seen the data unchanged
        std::uint32_t reverts{0};
        bool disabled{false};
        // The mesh already differed from its file (RaceMenu morphs a wig itself). FSMP may have read it before that, so
        // the first result is written and rebuilt even when it changes nothing.
        bool forceRebuild{false};
    };

    enum class HairVerdict { kRejected, kPending, kTooFar, kAccepted };

    struct HairDetection {
        HairVerdict verdict{HairVerdict::kRejected};
        std::size_t bodyVertices{0};  // Body mesh the distance test ran against
    };

    struct BodyChangeProbeState {
        std::int64_t lastProbeNs{0};
        std::int64_t lastChangeNs{0};
        std::uint64_t lastHash{0};
        std::uint64_t probes{0};
        std::uint64_t probesSinceChange{0};
        std::uint64_t changes{0};
        double costSumUs{0.0};
        double costMaxUs{0.0};
        std::vector<Vec3> lastPositions;
    };

    struct ActorTrack {
        std::atomic<std::uint32_t> formId{0};
        RE::ActorHandle handle;  // followers only
        std::string logName;     // followers only: put in front of every log line

        // Body (body_tracking.inl, body_scan.inl, body_lifecycle.inl)
        std::unordered_map<RE::BSGeometry*, ShapeState> shapes;
        RE::NiSkinInstance* snapshotBodySkin = nullptr;
        RE::BSGeometry* snapshotBodyGeometry = nullptr;
        std::atomic<RE::BSTriShape*> selectedBodyGeometry{nullptr};
        // Owning reference (UI-task thread only) so the selected geometry cannot be freed underneath us when the actor's
        // 3D is rebuilt. The atomic above is kept only as a cheap "is a Body selected" flag / raw identity.
        RE::NiPointer<RE::BSGeometry> selectedBodyGeometryRef;
        bool snapshotBodyIsPreferred = false;
        // The first discovered Body is provisional until it is confirmed (see MaybeAutoConfirmInitialBody).
        bool initialBodyBaselineConfirmed = false;
        bool initialBodyCandidateLogged = false;
        std::int64_t initialBodyCandidateFirstSeenNs = 0;
        bool notifyBodyUpdatedTimeoutWarned = false;
        std::atomic_bool initialBodyConfirmationPending{false};
        std::atomic_bool initialPlayerScanComplete{false};
        std::uint64_t fallbackConfirmHash = 0;
        std::int64_t fallbackStableSinceNs = 0;
        std::atomic<std::int64_t> bodySnapshotPublishedAtNs{0};
        std::atomic<std::uint64_t> bodySnapshotRevision{0};
        SnapshotStore<BodyDeformationSnapshot> bodySnapshot;
        BodyChangeProbeState bodyChangeProbe;
        std::int64_t lastScanNs = 0;    // followers only
        std::uint32_t emptyScans = 0;   // followers only

        // Hair (hair_detect.inl, collision_rebuild.inl)
        std::unordered_map<std::string, HairDetection> hairDetections;
        std::atomic_bool hairDetectJobActive{false};
        std::vector<RebuildTarget> rebuildTargets;
        // Last mapping per collision mesh name: keeps the anatomical anchors across armor swaps and re-equips.
        std::unordered_map<std::string, std::shared_ptr<const FsmpMappingSnapshot>> rebuildMappings;
        std::uint64_t rebuildSeenRevision = 0;
        std::int64_t rebuildRevisionChangedNs = 0;
        std::int64_t rebuildPendingSinceNs = 0;
        std::int64_t rebuildTargetAddedNs = 0;
        // The mesh is already deformed but FSMP could not be asked to read it: retried by the next checks, first at
        // their own pace (about 250 ms), then every 10 s until it works.
        bool rebuildRequestFailed = false;
        std::uint32_t rebuildRequestFailures = 0;
        std::int64_t rebuildLastRequestNs = 0;
        std::atomic_bool rebuildJobActive{false};
        // When the newest rebuild request was handed to Papyrus; 0 once Papyrus has run it. Cleared on a VM thread.
        std::atomic<std::int64_t> rebuildWaitingSinceNs{0};

        // Player only: did FSMP really rebuild? The objects FSMP simulated when Papyrus had run the request, see CheckRebuildHappened.
        std::mutex rebuildCheckMutex;
        std::vector<const void*> objectsBeforeRebuild;
        std::int64_t rebuildRanNs = 0;  // guarded by rebuildCheckMutex; 0 = nothing to check
        bool fullResetPending = false;

        // Worn armor (armor_collect.inl): geometry and partition of every piece, compared by address only.
        std::vector<std::pair<const void*, const void*>> armorSignature;
        std::uint64_t armorRevision = 1;
        std::int64_t armorChangedNs = 0;
        std::shared_ptr<const ArmorSurface> armorSurface;
        std::uint64_t armorSurfaceRevision = 0;

        // Status line (status_log.inl)
        std::string statusCandidate;
        std::string statusLogged;
        std::int64_t statusSinceNs = 0;
    };

    const std::shared_ptr<ActorTrack> g_playerTrack = std::make_shared<ActorTrack>();
    std::vector<std::shared_ptr<ActorTrack>> g_followerTracks;  // UI-task thread only

    thread_local ActorTrack* t_track = nullptr;
    thread_local RE::Actor* t_actor = nullptr;

    ActorTrack& Track() noexcept
    {
        return t_track ? *t_track : *g_playerTrack;
    }

    bool IsPlayerTrack() noexcept
    {
        return !t_track || t_track == g_playerTrack.get();
    }

    std::shared_ptr<ActorTrack> CurrentTrackRef()
    {
        if (!IsPlayerTrack()) {
            for (const auto& track : g_followerTracks) {
                if (track.get() == t_track)
                    return track;
            }
        }
        return g_playerTrack;
    }

    // Makes `track` the current actor of this thread. Only the UI-task thread may ask for the game object.
    class TrackScope {
    public:
        enum class Use { kActor, kNameOnly };

        explicit TrackScope(std::shared_ptr<ActorTrack> track, Use use = Use::kActor) :
            track_(std::move(track)), previousTrack_(t_track), previousActor_(t_actor)
        {
            if (use == Use::kActor && track_ != g_playerTrack)
                actor_ = track_->handle.get();
            t_track = track_.get();
            t_actor = actor_.get();
        }
        ~TrackScope()
        {
            t_track = previousTrack_;
            t_actor = previousActor_;
        }
        TrackScope(const TrackScope&) = delete;
        TrackScope& operator=(const TrackScope&) = delete;

    private:
        std::shared_ptr<ActorTrack> track_;
        RE::NiPointer<RE::Actor> actor_;
        ActorTrack* previousTrack_;
        RE::Actor* previousActor_;
    };

    // UI-task thread only. Null when a follower has been unloaded.
    RE::Actor* CurrentActor()
    {
        return IsPlayerTrack() ? RE::PlayerCharacter::GetSingleton() : t_actor;
    }
