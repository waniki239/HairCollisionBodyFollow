// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.

    std::string SanitizeFilePart(const std::string& value)
    {
        std::string result;
        result.reserve(value.size());
        for (const unsigned char ch : value) {
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') || ch == '-') {
                result.push_back(static_cast<char>(ch));
            } else {
                result.push_back('_');
            }
        }
        return result;
    }

    std::string IdentityToken(const void* value)
    {
        std::ostringstream out;
        out << std::hex << std::uppercase
            << reinterpret_cast<std::uintptr_t>(value);
        return out.str();
    }

    void DumpBodySnapshotCsv(const ShapeState& state, std::uint64_t revision)
    {
        if (!g_runtimeOptions.diagnosticsEnabled || state.vertices.empty() ||
            state.baselineVertices.size() != state.vertices.size()) {
            return;
        }
        try {
            const auto directory = SKSE::log::log_directory();
            if (!directory)
                return;

            const auto geometryId = IdentityToken(state.geometry);
            const auto skinId = IdentityToken(state.skin.get());
            const auto partitionId = IdentityToken(state.partition.get());
            // Include a process/session token as well as generation/revision so
            // repeated game launches cannot overwrite an earlier diagnostic run.
            const auto& sessionToken = GetDiagnosticSessionToken();
            const auto prefix =
                "HCBF_BodySnapshot_" + SanitizeFilePart(state.shapeName) +
                "_session" + sessionToken +
                "_g" + std::to_string(state.bodyGeneration) +
                "_r" + std::to_string(revision) +
                "_geo" + geometryId + "_skin" + skinId + "_part" + partitionId;

            const auto writePositions = [&](const char* label, const std::vector<Vec3>& vertices) {
                const auto file = *directory / (prefix + "_" + label + ".csv");
                std::ofstream out(file, std::ios::out | std::ios::trunc);
                if (!out) {
                    SKSE::log::warn("[HCBF] failed to open Body snapshot CSV '{}'", file.string());
                    return false;
                }
                out << "generation,revision,geometry,skin,partition,index,x,y,z\n"
                    << std::setprecision(9);
                for (std::size_t i = 0; i < vertices.size(); ++i) {
                    const auto& v = vertices[i];
                    out << state.bodyGeneration << ',' << revision << ','
                        << geometryId << ',' << skinId << ',' << partitionId << ','
                        << i << ',' << v.x << ',' << v.y << ',' << v.z << '\n';
                }
                out.close();
                if (!out) {
                    SKSE::log::warn("[HCBF] failed while writing Body snapshot CSV '{}'", file.string());
                    return false;
                }
                SKSE::log::info("[HCBF] exported Body snapshot {} vertices={} generation={} revision={} geometry={} skin={} partition={} file='{}'",
                    label, vertices.size(), state.bodyGeneration, revision,
                    geometryId, skinId, partitionId, file.string());
                return true;
            };

            // These are the exact ShapeState arrays copied into the published snapshot.
            // Both files share generation/revision and Geometry identity, preventing
            // accidental comparisons across a replacement Geometry or later update.
            writePositions("baseline", state.baselineVertices);
            writePositions("current", state.vertices);
        } catch (const std::exception& e) {
            SKSE::log::warn("[HCBF] Body snapshot CSV export failed: {}", e.what());
        }
    }

    void DumpPositionsCsv(const std::string& shapeName,
                          const std::string& label,
                          const std::vector<Vec3>& vertices)
    {
        if (!g_runtimeOptions.diagnosticsEnabled)
            return;
        try {
            const auto directory = SKSE::log::log_directory();
            if (!directory || vertices.empty()) {
                return;
            }

            const auto file = *directory /
                ("HCBF_" + SanitizeFilePart(shapeName) + "_" + label + ".csv");
            std::ofstream out(file, std::ios::out | std::ios::trunc);
            if (!out) {
                SKSE::log::warn("[HCBF] failed to open vertex CSV '{}'", file.string());
                return;
            }

            out << "index,x,y,z\n" << std::setprecision(9);
            for (std::size_t i = 0; i < vertices.size(); ++i) {
                const auto& v = vertices[i];
                out << i << ',' << v.x << ',' << v.y << ',' << v.z << '\n';
            }
            out.close();
            SKSE::log::info("[HCBF] exported {} vertices: {}", vertices.size(), file.string());
        } catch (const std::exception& e) {
            SKSE::log::warn("[HCBF] vertex CSV export failed for '{}': {}", shapeName, e.what());
        }
    }

    bool DumpTopologyCsv(const std::string& shapeName, RE::NiSkinPartition* partition)
    {
        if (!g_runtimeOptions.diagnosticsEnabled)
            return false;
        if (!partition || partition->numPartitions == 0 || partition->vertexCount == 0) {
            SKSE::log::warn("[HCBF] topology export skipped for '{}': missing partition", shapeName);
            return false;
        }

        try {
            const auto directory = SKSE::log::log_directory();
            if (!directory) {
                return false;
            }

            const auto file = *directory /
                ("HCBF_" + SanitizeFilePart(shapeName) + "_triangles.csv");
            std::ofstream out(file, std::ios::out | std::ios::trunc);
            if (!out) {
                SKSE::log::warn("[HCBF] failed to open topology CSV '{}'", file.string());
                return false;
            }

            out << "partition,triangle,local_a,local_b,local_c,shape_a,shape_b,shape_c\n";

            // Preserve every raw triList triple for before/after diagnostics.
            // The raw export intentionally retains the original values and the
            // legacy range/map columns; it does not affect runtime interpretation.
            const auto rawFile = *directory /
                ("HCBF_" + SanitizeFilePart(shapeName) + "_triangles_raw.csv");
            std::ofstream rawOut(rawFile, std::ios::out | std::ios::trunc);
            if (!rawOut) {
                SKSE::log::warn("[HCBF] failed to open raw topology CSV '{}'", rawFile.string());
                return false;
            }
            rawOut << "partition,triangle,part_vertices,partition_vertexCount,tri_a,tri_b,tri_c,"
                      "tri_all_lt_part_vertices,tri_all_lt_partition_vertexCount,"
                      "map_a,map_b,map_c,map_valid,rawIndexData_present\n";

            std::size_t exported = 0;
            std::size_t skippedPartitions = 0;
            std::size_t invalidLocalTriangles = 0;
            std::size_t invalidShapeMappings = 0;
            std::size_t rawTriangles = 0;
            std::size_t allWithinPartitionVertexCount = 0;
            std::size_t allWithinPartVertices = 0;
            for (std::uint32_t partitionIndex = 0;
                 partitionIndex < partition->numPartitions; ++partitionIndex) {
                auto& part = partition->partitions[partitionIndex];
                if (!part.triList || !part.vertexMap || part.vertices == 0 || part.triangles == 0) {
                    ++skippedPartitions;
                    continue;
                }

                // Build the inverse of vertexMap for diagnostics only:
                // shape-wide index -> partition-local vertex-buffer slot.
                const auto invalidLocalIndex = std::numeric_limits<std::uint32_t>::max();
                std::vector<std::uint32_t> shapeToLocal(partition->vertexCount, invalidLocalIndex);
                for (std::uint32_t localIndex = 0; localIndex < part.vertices; ++localIndex) {
                    const auto shapeIndex = static_cast<std::uint32_t>(part.vertexMap[localIndex]);
                    if (shapeIndex < partition->vertexCount &&
                        shapeToLocal[shapeIndex] == invalidLocalIndex) {
                        shapeToLocal[shapeIndex] = localIndex;
                    }
                }

                for (std::uint32_t triangleIndex = 0;
                     triangleIndex < part.triangles; ++triangleIndex) {
                    const auto offset = static_cast<std::size_t>(triangleIndex) * 3;
                    const auto a = static_cast<std::uint32_t>(part.triList[offset + 0]);
                    const auto b = static_cast<std::uint32_t>(part.triList[offset + 1]);
                    const auto c = static_cast<std::uint32_t>(part.triList[offset + 2]);
                    const bool withinPart = part.vertices != 0 &&
                        a < part.vertices && b < part.vertices && c < part.vertices;
                    const bool withinPartition =
                        a < partition->vertexCount && b < partition->vertexCount && c < partition->vertexCount;
                    const bool mapAvailable = part.vertexMap && withinPart;
                    std::uint32_t shapeA = 0, shapeB = 0, shapeC = 0;
                    bool mapValid = false;
                    if (mapAvailable) {
                        shapeA = static_cast<std::uint32_t>(part.vertexMap[a]);
                        shapeB = static_cast<std::uint32_t>(part.vertexMap[b]);
                        shapeC = static_cast<std::uint32_t>(part.vertexMap[c]);
                        mapValid = shapeA < partition->vertexCount &&
                            shapeB < partition->vertexCount && shapeC < partition->vertexCount;
                    }

                    rawOut << partitionIndex << ',' << triangleIndex << ','
                           << part.vertices << ',' << partition->vertexCount << ','
                           << a << ',' << b << ',' << c << ','
                           << (withinPart ? 1 : 0) << ',' << (withinPartition ? 1 : 0) << ',';
                    if (mapAvailable)
                        rawOut << shapeA << ',' << shapeB << ',' << shapeC << ',';
                    else
                        rawOut << ",,,";
                    rawOut << (mapValid ? 1 : 0) << ','
                           << (part.buffData && part.buffData->rawIndexData ? 1 : 0) << '\n';
                    ++rawTriangles;
                    if (withinPart) ++allWithinPartVertices;
                    if (withinPartition) ++allWithinPartitionVertexCount;

                    // triList values are shape-wide indices. Resolve their
                    // corresponding local slots only for the CSV's local_* columns.
                    const bool mappedToThisPartition =
                        withinPartition &&
                        shapeToLocal[a] != invalidLocalIndex &&
                        shapeToLocal[b] != invalidLocalIndex &&
                        shapeToLocal[c] != invalidLocalIndex;
                    if (!withinPartition) {
                        ++invalidLocalTriangles;
                        continue;
                    }
                    if (!mappedToThisPartition) {
                        ++invalidShapeMappings;
                        continue;
                    }

                    out << partitionIndex << ',' << triangleIndex << ','
                        << shapeToLocal[a] << ',' << shapeToLocal[b] << ',' << shapeToLocal[c] << ','
                        << a << ',' << b << ',' << c << '\n';
                    ++exported;
                }
            }
            out.close();
            rawOut.close();

            const auto vertexFile = *directory /
                ("HCBF_" + SanitizeFilePart(shapeName) + "_partition_vertices.csv");
            std::ofstream vertexOut(vertexFile, std::ios::out | std::ios::trunc);
            if (!vertexOut) {
                SKSE::log::warn("[HCBF] failed to open partition vertex CSV '{}'", vertexFile.string());
            } else {
                vertexOut << "partition,local_index,shape_index,x,y,z\n";
                std::size_t exportedVertices = 0;
                for (std::uint32_t partitionIndex = 0;
                     partitionIndex < partition->numPartitions; ++partitionIndex) {
                    auto& part = partition->partitions[partitionIndex];
                    if (!part.buffData || !part.buffData->rawVertexData || !part.vertexMap || part.vertices == 0) {
                        continue;
                    }
                    const auto stride = part.vertexDesc.GetSize();
                    const auto positionOffset = part.vertexDesc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_POSITION);
                    if (stride < positionOffset + sizeof(float) * 3) {
                        continue;
                    }
                    const auto* raw = part.buffData->rawVertexData;
                    for (std::uint32_t localIndex = 0; localIndex < part.vertices; ++localIndex) {
                        const auto shapeIndex = static_cast<std::uint32_t>(part.vertexMap[localIndex]);
                        if (shapeIndex >= partition->vertexCount) {
                            continue;
                        }
                        float xyz[3]{};
                        std::memcpy(xyz, raw + static_cast<std::size_t>(localIndex) * stride + positionOffset, sizeof(xyz));
                        vertexOut << partitionIndex << ',' << localIndex << ',' << shapeIndex << ','
                                  << xyz[0] << ',' << xyz[1] << ',' << xyz[2] << '\n';
                        ++exportedVertices;
                    }
                }
                vertexOut.close();
                SKSE::log::info(
                    "[HCBF] exported {} partition-local vertices for shape='{}': {}",
                    exportedVertices, shapeName, vertexFile.string());
            }

            SKSE::log::info(
                "[HCBF] exported {} topology triangles across {} partitions for shape='{}': {}",
                exported, partition->numPartitions, shapeName, file.string());
            SKSE::log::info(
                "[HCBF] raw topology diagnostics shape='{}': rawTriangles={} allWithinPartVertices={} allWithinPartitionVertexCount={} rawCsv='{}'",
                shapeName, rawTriangles, allWithinPartVertices, allWithinPartitionVertexCount, rawFile.string());
            if (skippedPartitions || invalidLocalTriangles || invalidShapeMappings) {
                SKSE::log::warn(
                    "[HCBF] topology export skipped items for shape='{}': partitions={} invalidLocalTriangles={} invalidShapeMappings={}",
                    shapeName, skippedPartitions, invalidLocalTriangles, invalidShapeMappings);
            }
            return exported > 0;
        } catch (const std::exception& e) {
            SKSE::log::warn("[HCBF] topology CSV export failed for '{}': {}", shapeName, e.what());
            return false;
        }
    }


    void DumpFsmpMappingCsv(const FsmpBaselineCapture& fsmp,
                            const BodyDeformationSnapshot& body,
                            const FsmpMappingSnapshot& mapping)
    {
        if (!g_runtimeOptions.diagnosticsEnabled)
            return;
        const auto& out = mapping;
        try {
            const auto directory = SKSE::log::log_directory();
            if (directory) {
                std::string safeBodyName = fsmp.bodyName.empty() ? "unknown" : fsmp.bodyName;
                for (auto& ch : safeBodyName) {
                    const auto c = static_cast<unsigned char>(ch);
                    if (!std::isalnum(c) && ch != '_' && ch != '-') ch = '_';
                }
                // Keep every successfully built mapping snapshot. A body ID alone is
                // not a unique diagnostic identity: the same FSMP body can be remapped
                // for a new Body generation/revision or recaptured after a lifecycle
                // transition. The sequence also prevents a repeated build of the exact
                // same identity from truncating an earlier export.
                const auto& mappingSessionToken = GetDiagnosticSessionToken();
                static std::atomic<std::uint64_t> mappingExportSequence{0};
                const auto exportSequence = mappingExportSequence.fetch_add(1, std::memory_order_relaxed) + 1;
                const auto file = *directory /
                    ("HCBF_FSMP_mapping_" + safeBodyName +
                     "_session" + mappingSessionToken +
                     "_body" + std::to_string(fsmp.bodyId) +
                     "_capture" + std::to_string(fsmp.captureKey) +
                     "_epoch" + std::to_string(fsmp.trackingEpoch) +
                     "_g" + std::to_string(body.generation) +
                     "_r" + std::to_string(body.revision) +
                     "_n" + std::to_string(exportSequence) + ".csv");
                std::ofstream outFile(file, std::ios::out | std::ios::trunc);
                if (outFile) {
                    outFile << "session_token,body_id,capture_key,tracking_epoch,body_generation,body_revision,export_sequence,fsmp_index,fsmp_x,fsmp_y,fsmp_z,body_triangle,body_vertex_a,body_vertex_b,body_vertex_c,bary_a,bary_b,bary_c,anchor_x,anchor_y,anchor_z,offset_x,offset_y,offset_z,anchor_distance\n"
                            << std::setprecision(9);
                    for (std::size_t i = 0; i < out.vertices.size(); ++i) {
                        const auto& map = out.vertices[i];
                        const auto& tri = body.triangles[map.triangle];
                        const auto& pos = fsmp.positions[i];
                        outFile << mappingSessionToken << ',' << fsmp.bodyId << ',' << fsmp.captureKey << ',' << fsmp.trackingEpoch << ','
                            << body.generation << ',' << body.revision << ',' << exportSequence << ','
                            << i << ',' << pos.x << ',' << pos.y << ',' << pos.z << ','
                            << map.triangle << ',' << tri.a << ',' << tri.b << ',' << tri.c << ','
                            << map.barycentric.x << ',' << map.barycentric.y << ',' << map.barycentric.z << ','
                            << map.closestBodyPoint.x << ',' << map.closestBodyPoint.y << ',' << map.closestBodyPoint.z << ','
                            << map.offset.x << ',' << map.offset.y << ',' << map.offset.z << ','
                            << map.surfaceDistance << '\n';
                    }
                    outFile.close();
                    if (outFile) {
                        SKSE::log::info(
                            "[HCBF] exported FSMP mapping CSV bodyId={} captureKey={} epoch={} bodyGeneration={} bodyRevision={} sequence={} vertices={} file='{}'",
                            fsmp.bodyId, fsmp.captureKey, fsmp.trackingEpoch, body.generation,
                            body.revision, exportSequence, out.vertices.size(), file.string());
                    } else {
                        SKSE::log::warn("[HCBF] failed while writing FSMP mapping CSV '{}'", file.string());
                    }
                } else {
                    SKSE::log::warn("[HCBF] failed to open FSMP mapping CSV '{}'", file.string());
                }
            }
        } catch (const std::exception& e) {
            SKSE::log::warn("[HCBF] failed to export FSMP mapping CSV: {}", e.what());
        }
    }
