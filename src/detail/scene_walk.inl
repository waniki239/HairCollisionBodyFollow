// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: walks the nodes of a character. Every search for a mesh goes through here. No game types, also used
// by tests/follow. Included by main.cpp inside its private namespace.

    // NiTArray::size() leaves out empty slots. After an outfit change a node can have some, and a loop up to size() then
    // misses its last children.
    template <class Node, class Visit>
    void ForEachChild(Node& node, Visit&& visit)
    {
        const auto& children = node.GetChildren();
        const auto slots = std::min<std::uint32_t>(children.free_idx(), children.capacity());
        for (std::uint32_t i = 0; i < slots; ++i) {
            if (auto* child = children[i].get())
                visit(child);
        }
    }

    // Visits `root` and everything below it, parents first and children in their order, until `visit` returns true. Walks
    // downward only, so it never reads the parent pointer of a detached node.
    template <class Object, class Visit>
    bool WalkTree(Object* root, Visit&& visit)
    {
        std::vector<Object*> stack, children;
        if (root)
            stack.push_back(root);
        for (std::size_t visited = 0; !stack.empty() && visited < 100000; ++visited) {
            auto* object = stack.back();
            stack.pop_back();
            if (visit(object))
                return true;
            if (auto* node = object->AsNode()) {
                children.clear();
                ForEachChild(*node, [&](Object* child) { children.push_back(child); });
                stack.insert(stack.end(), children.rbegin(), children.rend());
            }
        }
        return false;
    }
