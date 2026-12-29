// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
    // Engine-independent reader for the unmorphed ("rest") vertices of a skinned
    // BSTriShape stored in a Skyrim SE NIF (Gamebryo 20.2.0.7, BS stream 100).
    // Skinned body shapes keep their vertex data and triangles in NiSkinPartition.
    // The reader works on a byte buffer only; the caller obtains the bytes through
    // the game's resource system so BSA archives and loose-file overrides apply.
    // Included by main.cpp inside the private namespace after Vec3/Triangle exist.

    struct NifRestShape {
        std::vector<Vec3> positions;
        std::vector<Triangle> triangles;
        std::uint64_t triangleHash{0};
        // False when the shape has several skin partitions: the triangle list is then read, but
        // not compared (validation relies on vertex count and edge-length ratios).
        bool trianglesComplete{true};
        std::uint32_t partitionCount{1};
    };

    inline std::uint64_t HashTriangleList(const std::vector<Triangle>& triangles) noexcept
    {
        // FNV-1a 64 over little-endian uint32 triangle indices (a, b, c per triangle).
        std::uint64_t hash = 14695981039346656037ULL;
        const auto mix = [&hash](std::uint32_t value) {
            for (int shift = 0; shift < 32; shift += 8) {
                hash ^= static_cast<std::uint8_t>((value >> shift) & 0xFFu);
                hash *= 1099511628211ULL;
            }
        };
        for (const auto& triangle : triangles) {
            mix(triangle.a);
            mix(triangle.b);
            mix(triangle.c);
        }
        return hash;
    }

    class NifByteReader {
    public:
        NifByteReader(const std::uint8_t* data, std::size_t size) noexcept : data_(data), size_(size) {}
        bool ok() const noexcept { return ok_; }
        std::size_t position() const noexcept { return position_; }
        bool Seek(std::size_t position) noexcept
        {
            if (position > size_) return ok_ = false;
            position_ = position;
            return true;
        }
        bool Skip(std::uint64_t count) noexcept
        {
            if (!ok_ || count > size_ - position_) return ok_ = false;
            position_ += static_cast<std::size_t>(count);
            return true;
        }
        template <class T>
        T Read() noexcept
        {
            T value{};
            if (!ok_ || sizeof(T) > size_ - position_) {
                ok_ = false;
                return value;
            }
            std::memcpy(&value, data_ + position_, sizeof(T));
            position_ += sizeof(T);
            return value;
        }
        std::string ReadSizedString(std::uint32_t maxLength) noexcept
        {
            const auto length = Read<std::uint32_t>();
            if (!ok_ || length > maxLength || length > size_ - position_) {
                ok_ = false;
                return {};
            }
            std::string text(reinterpret_cast<const char*>(data_ + position_), length);
            position_ += length;
            return text;
        }
        const std::uint8_t* Data() const noexcept { return data_; }
        std::size_t Size() const noexcept { return size_; }

    private:
        const std::uint8_t* data_;
        std::size_t size_;
        std::size_t position_{0};
        bool ok_{true};
    };

    struct NifBlock {
        std::string_view type;  // points into NifHeader::types
        std::size_t offset;
        std::uint32_t size;
    };

    struct NifHeader {
        NifHeader() = default;
        NifHeader(const NifHeader&) = delete;
        NifHeader& operator=(const NifHeader&) = delete;
        std::vector<std::string> types;
        std::vector<std::string> strings;
        std::vector<NifBlock> blocks;
        std::uint32_t stream = 0;  // 100: Skyrim SE, 83: Skyrim LE (still loaded by SE; other mesh blocks, same header)

        bool HasString(std::int32_t index) const noexcept
        {
            return index >= 0 && static_cast<std::size_t>(index) < strings.size();
        }
    };

    inline bool ParseNifHeader(const std::uint8_t* data, std::size_t size, NifHeader& out, std::string& error)
    {
        NifByteReader reader(data, size);
        constexpr std::string_view kMagic = "Gamebryo File Format, Version 20.2.0.7\n";
        if (size < kMagic.size() || std::memcmp(data, kMagic.data(), kMagic.size()) != 0) {
            error = "not a Gamebryo 20.2.0.7 NIF";
            return false;
        }
        reader.Seek(kMagic.size());
        reader.Skip(4);                        // binary version
        if (reader.Read<std::uint8_t>() != 1) { // little endian
            error = "unsupported endianness";
            return false;
        }
        reader.Skip(4);                        // user version
        const auto blockCount = reader.Read<std::uint32_t>();
        const auto userVersion2 = reader.Read<std::uint32_t>();
        if (!reader.ok() || (userVersion2 != 100 && userVersion2 != 83) || blockCount == 0 || blockCount > 100000) {
            error = "unsupported NIF stream version or block count";
            return false;
        }
        out.stream = userVersion2;
        for (int i = 0; i < 3; ++i) {          // author, process script, export script
            const auto length = reader.Read<std::uint8_t>();
            reader.Skip(length);
        }
        const auto typeCount = reader.Read<std::uint16_t>();
        out.types.reserve(typeCount);
        for (std::uint16_t i = 0; i < typeCount && reader.ok(); ++i)
            out.types.push_back(reader.ReadSizedString(256));
        std::vector<std::uint16_t> blockTypes(blockCount);
        std::vector<std::uint32_t> blockSizes(blockCount);
        for (auto& value : blockTypes) value = reader.Read<std::uint16_t>();
        for (auto& value : blockSizes) value = reader.Read<std::uint32_t>();
        const auto stringCount = reader.Read<std::uint32_t>();
        reader.Skip(4);                        // max string length
        if (!reader.ok() || stringCount > 100000) {
            error = "corrupt NIF header";
            return false;
        }
        out.strings.reserve(stringCount);
        for (std::uint32_t i = 0; i < stringCount && reader.ok(); ++i)
            out.strings.push_back(reader.ReadSizedString(4096));
        reader.Skip(4);                        // group count
        if (!reader.ok()) {
            error = "corrupt NIF header";
            return false;
        }

        out.blocks.reserve(blockCount);
        std::size_t offset = reader.position();
        for (std::uint32_t i = 0; i < blockCount; ++i) {
            if (blockTypes[i] >= out.types.size() || blockSizes[i] > size - offset) {
                error = "corrupt NIF block table";
                return false;
            }
            out.blocks.push_back({out.types[blockTypes[i]], offset, blockSizes[i]});
            offset += blockSizes[i];
        }
        return true;
    }

    // What FSMP needs to know about a worn model: its physics XML files and the names its shapes have in the file.
    struct NifWornInfo {
        std::vector<std::string> xmlPaths;
        std::vector<std::string> shapes;
    };

    inline bool ReadNifWornInfo(const std::uint8_t* data, std::size_t size, NifWornInfo& out, std::string& error)
    {
        out = {};
        NifHeader header;
        if (!ParseNifHeader(data, size, header, error))
            return false;
        for (const auto& block : header.blocks) {
            NifByteReader reader(data + block.offset, block.size);
            if (block.type == "NiStringExtraData") {
                const auto name = reader.Read<std::int32_t>();
                const auto value = reader.Read<std::int32_t>();
                if (reader.ok() && header.HasString(name) && header.HasString(value) &&
                    header.strings[static_cast<std::size_t>(name)] == "HDT Skinned Mesh Physics Object")
                    out.xmlPaths.push_back(header.strings[static_cast<std::size_t>(value)]);
            } else if (block.type == "BSTriShape" || block.type == "BSDynamicTriShape" || block.type == "BSSubIndexTriShape" ||
                       block.type == "NiTriShape") {
                const auto name = reader.Read<std::int32_t>();
                if (reader.ok() && header.HasString(name))
                    out.shapes.push_back(header.strings[static_cast<std::size_t>(name)]);
            }
        }
        return true;
    }

    // Returns false and fills `error` when the buffer is not a supported NIF or the
    // named shape is absent. The vertex data is one shape-wide buffer for all partitions.
    // Shapes with several partitions return no triangle hash, and no triangles when an index is out of range.
    inline bool ParseNifRestShape(const std::uint8_t* data,
                                  std::size_t size,
                                  std::string_view shapeName,
                                  NifRestShape& out,
                                  std::string& error)
    {
        out = {};
        NifHeader header;
        if (!ParseNifHeader(data, size, header, error))
            return false;
        if (header.stream != 100) {
            error = "Skyrim LE mesh format";
            return false;
        }
        const auto& strings = header.strings;
        const auto& blocks = header.blocks;

        for (std::size_t i = 0; i < blocks.size(); ++i) {
            if (blocks[i].type != "BSTriShape" || blocks[i].size < 4)
                continue;
            NifByteReader shape(data + blocks[i].offset, blocks[i].size);
            const auto nameIndex = shape.Read<std::int32_t>();
            if (nameIndex < 0 || static_cast<std::size_t>(nameIndex) >= strings.size() ||
                strings[static_cast<std::size_t>(nameIndex)] != shapeName)
                continue;

            // The skin partition is the next NiSkinPartition block after this shape.
            const NifBlock* partitionBlock = nullptr;
            for (std::size_t j = i + 1; j < blocks.size() && j <= i + 6; ++j) {
                if (blocks[j].type == "NiSkinPartition") {
                    partitionBlock = &blocks[j];
                    break;
                }
                if (blocks[j].type == "BSTriShape")
                    break;
            }
            if (!partitionBlock) {
                error = "shape has no NiSkinPartition";
                return false;
            }

            NifByteReader part(data + partitionBlock->offset, partitionBlock->size);
            const auto partitionCount = part.Read<std::uint32_t>();
            const auto dataSize = part.Read<std::uint32_t>();
            const auto vertexSize = part.Read<std::uint32_t>();
            part.Skip(8);                      // vertex descriptor
            if (!part.ok() || partitionCount == 0 || partitionCount > 64 || vertexSize < 12 ||
                vertexSize > 256 || dataSize == 0 || dataSize % vertexSize != 0) {
                error = "unsupported skin partition layout";
                return false;
            }
            const std::size_t vertexCount = dataSize / vertexSize;
            const std::size_t vertexDataOffset = part.position();
            if (!part.Skip(dataSize)) {
                error = "truncated skin partition vertex data";
                return false;
            }
            out.positions.resize(vertexCount);
            for (std::size_t v = 0; v < vertexCount; ++v) {
                float xyz[3];
                std::memcpy(xyz, data + partitionBlock->offset + vertexDataOffset + v * vertexSize, sizeof(xyz));
                out.positions[v] = {xyz[0], xyz[1], xyz[2]};
            }

            out.partitionCount = partitionCount;
            const bool singlePartition = partitionCount == 1;
            if (!singlePartition) {
                // Walk every partition to prove the layout is understood (the walk must
                // end exactly at the block end).
                bool indicesValid = true;
                for (std::uint32_t p = 0; p < partitionCount; ++p) {
                    const auto nv = part.Read<std::uint16_t>();
                    const auto nt = part.Read<std::uint16_t>();
                    const auto nbones = part.Read<std::uint16_t>();
                    const auto nstrips = part.Read<std::uint16_t>();
                    const auto nweights = part.Read<std::uint16_t>();
                    part.Skip(2ull * nbones);
                    const auto hasMap = part.Read<std::uint8_t>();
                    if (!part.ok() || nstrips != 0 || nv == 0 || nv > vertexCount) {
                        error = "unsupported multi-partition layout (strips or vertex counts)";
                        return false;
                    }
                    if (hasMap) part.Skip(2ull * nv);
                    const auto hasWeights = part.Read<std::uint8_t>();
                    if (hasWeights) part.Skip(4ull * nweights * nv);
                    const auto hasFaces = part.Read<std::uint8_t>();
                    if (hasFaces) part.Skip(6ull * nt);
                    const auto hasBoneIndices = part.Read<std::uint8_t>();
                    if (hasBoneIndices) part.Skip(1ull * nweights * nv);
                    part.Skip(2);              // LOD level, global vertex buffer flag
                    part.Skip(8);              // vertex descriptor
                    // Triangle copy: its indices are shape-wide, those of the faces above belong to the partition.
                    for (std::uint32_t t = 0; t < nt && part.ok(); ++t) {
                        const auto a = part.Read<std::uint16_t>();
                        const auto b = part.Read<std::uint16_t>();
                        const auto c = part.Read<std::uint16_t>();
                        indicesValid = indicesValid && a < vertexCount && b < vertexCount && c < vertexCount;
                        out.triangles.push_back({a, b, c});
                    }
                    if (!part.ok()) {
                        error = "truncated multi-partition data";
                        return false;
                    }
                }
                if (part.position() != partitionBlock->size) {
                    error = "unrecognized multi-partition layout";
                    return false;
                }
                if (!indicesValid)
                    out.triangles.clear();
                out.triangleHash = 0;
                out.trianglesComplete = false;
                return true;
            }

            const auto partVertices = part.Read<std::uint16_t>();
            const auto partTriangles = part.Read<std::uint16_t>();
            const auto boneCount = part.Read<std::uint16_t>();
            const auto stripCount = part.Read<std::uint16_t>();
            const auto weightsPerVertex = part.Read<std::uint16_t>();
            part.Skip(2ull * boneCount);
            const auto hasVertexMap = part.Read<std::uint8_t>();
            if (hasVertexMap) part.Skip(2ull * partVertices);
            const auto hasWeights = part.Read<std::uint8_t>();
            if (hasWeights) part.Skip(4ull * weightsPerVertex * partVertices);
            part.Skip(2ull * stripCount);
            const auto hasFaces = part.Read<std::uint8_t>();
            if (!part.ok() || stripCount != 0 || !hasFaces || partVertices != vertexCount) {
                error = "unsupported partition topology (strips or vertex-count mismatch)";
                return false;
            }
            out.triangles.resize(partTriangles);
            for (std::uint16_t t = 0; t < partTriangles; ++t) {
                const auto a = part.Read<std::uint16_t>();
                const auto b = part.Read<std::uint16_t>();
                const auto c = part.Read<std::uint16_t>();
                if (!part.ok() || a >= vertexCount || b >= vertexCount || c >= vertexCount) {
                    error = "triangle index out of range";
                    return false;
                }
                out.triangles[t] = {a, b, c};
            }
            out.triangleHash = HashTriangleList(out.triangles);
            return true;
        }
        error = "shape not found";
        return false;
    }
