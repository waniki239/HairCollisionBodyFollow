// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: recognises a mesh that HCBF has deformed before. No game types, also used by tests/follow.
// Included by main.cpp inside its private namespace, before collision_rebuild.inl.
//
// A collision mesh can be replaced by a copy of what it holds at that moment; what does it is not known. The copy looks like a new mesh, but
// its positions are the deformed ones. Taking them for the authored shape would deform it again, once per replacement.

    class DeformedMeshMemory {
    public:
        // `authored`: what the deformation starts from. `written`: what the mesh was given.
        void Remember(const std::string& key, const std::vector<Vec3>& authored, const std::vector<Vec3>& written)
        {
            auto it = std::find_if(entries_.begin(), entries_.end(),
                [&](const Entry& entry) { return entry.key == key && Same(entry.authored, authored); });
            if (it == entries_.end()) {
                if (entries_.size() >= kMaxEntries)
                    entries_.erase(entries_.begin());
                entries_.push_back({key, authored, {}});
            } else {
                std::rotate(it, it + 1, entries_.end());  // the latest last
            }
            auto& shapes = entries_.back().written;
            std::erase_if(shapes, [&](const std::vector<Vec3>& shape) { return Same(shape, written); });
            if (shapes.size() >= kMaxShapes)
                shapes.erase(shapes.begin());
            shapes.push_back(written);
        }

        // The authored positions when `positions` is something HCBF has written, otherwise null. Valid until Remember.
        const std::vector<Vec3>* Authored(const std::string& key, const std::vector<Vec3>& positions) const
        {
            for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
                if (it->key == key && std::any_of(it->written.begin(), it->written.end(),
                                          [&](const std::vector<Vec3>& shape) { return Same(shape, positions); }))
                    return &it->authored;
            }
            return nullptr;
        }

    private:
        static constexpr std::size_t kMaxEntries = 24;
        static constexpr std::size_t kMaxShapes = 4;
        static constexpr float kTolerance = 0.001f;

        struct Entry {
            std::string key;
            std::vector<Vec3> authored;
            std::vector<std::vector<Vec3>> written;
        };

        static bool Same(const std::vector<Vec3>& a, const std::vector<Vec3>& b)
        {
            return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Vec3& p, const Vec3& q) {
                return LengthSquared(Subtract(p, q)) <= kTolerance * kTolerance;
            });
        }

        std::vector<Entry> entries_;
    };
