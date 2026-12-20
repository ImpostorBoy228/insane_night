#pragma once

struct BatchKey {
    bgfx::ProgramHandle program;
    bgfx::UniformHandle texUniform;
    bgfx::TextureHandle tex;
    const bgfx::VertexLayout* layout;
    uint64_t state;
    uint32_t samplerFlags = BGFX_SAMPLER_NONE;
};

struct BatchChunk {
    uint32_t vertexOffset = 0;
    uint32_t vertexCount = 0;
    bool index32 = false;
    std::vector<uint16_t> indices16;
    std::vector<uint32_t> indices32;
};

inline std::vector<BatchChunk> chunkBatch(
        const std::vector<uint32_t> &indices,
        uint32_t vertexCount,
        const std::vector<uint32_t> &widgetBases) {
    std::vector<BatchChunk> out;
    if (indices.empty()) return out;

    constexpr uint32_t MAXV = 65535;
    const size_t n = widgetBases.size();
    std::vector<uint32_t> widgetEnds(n);
    for (size_t i = 0; i < n; ++i)
        widgetEnds[i] = (i + 1 < n) ? widgetBases[i + 1] : vertexCount;

    size_t i = 0;
    while (i < n) {
        uint32_t start = widgetBases[i];
        uint32_t count = 0;
        size_t j = i;
        while (j < n) {
            uint32_t wcount = widgetEnds[j] - widgetBases[j];
            if (count > 0 && count + wcount > MAXV) break;
            count += wcount;
            ++j;
            if (wcount > MAXV) break; // oversized widget handled alone below
        }

        BatchChunk ch;
        ch.vertexOffset = start;
        ch.vertexCount = count;
        if (count > MAXV) {
            ch.index32 = true;
            ch.indices32.reserve(indices.size());
            for (uint32_t idx : indices)
                if (idx >= start && idx < start + count)
                    ch.indices32.push_back(idx - start);
        } else {
            ch.indices16.reserve(indices.size());
            for (uint32_t idx : indices)
                if (idx >= start && idx < start + count)
                    ch.indices16.push_back(static_cast<uint16_t>(idx - start));
        }
        out.push_back(std::move(ch));
        i = j;
    }
    return out;
}

class JohnPork {
    struct Batch {
        BatchKey key;
        std::vector<uint8_t> vertices;
        std::vector<uint32_t> indices;
        uint32_t vertexCount = 0;
        uint32_t vertexStride = 0;
        std::vector<uint32_t> widgetBases;
    };
    std::vector<Batch> batches;

    Batch* getOrCreate(const BatchKey &key) {
        for (auto &b : batches)
            if (b.key.program.idx == key.program.idx &&
                b.key.texUniform.idx == key.texUniform.idx &&
                b.key.tex.idx == key.tex.idx &&
                b.key.layout == key.layout &&
                b.key.state == key.state &&
                b.key.samplerFlags == key.samplerFlags)
                return &b;
        return &batches.emplace_back();
    }

public:
    void reserve(size_t count) {
        if (batches.capacity() < count) batches.reserve(count);
    }

    template<typename IndexT>
    void pushGeometry(const BatchKey &key,
        const void* vertData, uint32_t vertCount, uint32_t vertStride,
        const IndexT* idxData, uint32_t idxCount) {
        auto* batch = getOrCreate(key);
        if (batch->vertices.empty()) {
            batch->key = key;
            batch->vertexStride = vertStride;
        }

        uint32_t base = batch->vertexCount;
        batch->widgetBases.push_back(base);
        for (uint32_t i = 0; i < idxCount; ++i)
            batch->indices.push_back(base + static_cast<uint32_t>(idxData[i]));

        const uint8_t* src = static_cast<const uint8_t*>(vertData);
        batch->vertices.insert(batch->vertices.end(), src, src + vertCount * vertStride);
        batch->vertexCount += vertCount;
    }

    void flush(uint16_t viewId) {
        for (auto &batch : batches) {
            if (batch.vertices.empty()) continue;

            auto chunks = chunkBatch(batch.indices, batch.vertexCount, batch.widgetBases);
            for (auto &ch : chunks) {
                bgfx::TransientVertexBuffer tvb;
                bgfx::TransientIndexBuffer tib;
                const uint32_t idxCount = static_cast<uint32_t>(
                    ch.index32 ? ch.indices32.size() : ch.indices16.size());
                if (!bgfx::allocTransientBuffers(&tvb, *batch.key.layout, ch.vertexCount,
                    &tib, idxCount, ch.index32))
                    continue;

                std::memcpy(tvb.data,
                    batch.vertices.data() + ch.vertexOffset * batch.vertexStride,
                    ch.vertexCount * batch.vertexStride);

                if (ch.index32)
                    std::memcpy(tib.data, ch.indices32.data(), ch.indices32.size() * sizeof(uint32_t));
                else
                    std::memcpy(tib.data, ch.indices16.data(), ch.indices16.size() * sizeof(uint16_t));

                bgfx::setVertexBuffer(0, &tvb);
                bgfx::setIndexBuffer(&tib);
                if (bgfx::isValid(batch.key.tex))
                    bgfx::setTexture(0, batch.key.texUniform, batch.key.tex, batch.key.samplerFlags);
                bgfx::setState(batch.key.state);
                bgfx::submit(viewId, batch.key.program);
            }
        }
        batches.clear();
    }

    void clear() { batches.clear(); }
};
