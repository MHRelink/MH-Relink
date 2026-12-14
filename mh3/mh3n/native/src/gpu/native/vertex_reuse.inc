    // ---- the vertex cache (perf3) ----
    // A draw's vertex buffer read from guest memory (VertexBuffer::source), 512 bytes or more, is copied once into the
    // room after the vertex ring (vcache_base_, vcache_bytes_; the same VkBuffer, so a pull draw reaches it through its
    // one binding) and bound there by every later draw of the same vertices (the same source, count and strides) until
    // that memory is written: the CPU's flush of it (FlushRegion: the game flushes what it writes, as the console's
    // GPU needs) or a write of the GPU's there (a fill, transfer, DMA or write-back: wherever the texture cache is told
    // of one), VcDrop. A sample of the vertices (VcSpot: 64 bytes at four places) is compared at each use as well, as
    // the texture cache's spot check does. MHXX's Bherna copies 3.3 MB of vertices a frame into the ring, nearly all of
    // them the same every frame (the CPU flushes about 430 KB a frame). The room is used in order; when it is full the
    // recording is submitted, the GPU waited for and the cache emptied (VcReset). MH4N_VERTEX_CACHE_MB=0: off.
    struct VcKey {
        const u8* source = nullptr;
        u32 vertices = 0, stride = 0, source_stride = 0;
        bool operator==(const VcKey&) const = default;
    };
    struct VcKeyHash {
        size_t operator()(const VcKey& k) const {
            u64 h = reinterpret_cast<std::uintptr_t>(k.source) * 0x9E3779B97F4A7C15ull;
            h ^= (u64{k.vertices} << 32 | k.stride << 16 | k.source_stride) * 0xC2B2AE3D27D4EB4Full;
            return static_cast<size_t>(h ^ (h >> 31));
        }
    };
    // (render2) the guest memory an entry of either cache copies, and whether its copy is good: what VcDrop reads, through
    // the pages index (vc_pages_)
    struct VcRange {
        u32 paddr = 0, bytes = 0;  // the guest memory it copies (physical)
        bool valid = false;
        bool indexed = false;      // listed in vc_pages_ (an entry's range never changes: the same key, the same memory)
    };
    struct VcEntry : VcRange {
        u64 offset = 0;            // its copy, in the vertex ring's buffer
        u64 spot = 0;              // VcSpot of the guest memory when it was copied
    };
    static u64 VcSpot(const u8* p, u64 n) {
        u64 h = n * 0x100000001B3ull;
        if (n < 64) {  // (a short one whole: the samples below would read past its end)
            for (u64 i = 0; i < n; ++i) h = (h ^ p[i]) * 0x100000001B3ull;
            return h ^ (h >> 29);
        }
        const u64 at[4] = {0, (n / 3) & ~u64{7}, (2 * n / 3) & ~u64{7}, n - 16};
        for (u64 a : at) {
            u64 x, y;
            std::memcpy(&x, p + a, 8);
            std::memcpy(&y, p + a + 8, 8);
            h = (h ^ x) * 0x100000001B3ull;
            h = (h ^ y) * 0x100000001B3ull;
            h ^= h >> 29;
        }
        return h;
    }
    // The buffer's copy in the cache (its offset in the vertex ring's buffer): the one made before, or one made now in
    // `room` bytes (the caller made sure they are free).
    u64 VcLookup(const vertex::VertexBuffer& b, u64 room) {
        const u64 guest = u64{b.source_stride} * b.vertex_count;
        const u64 spot = VcSpot(b.source, guest);
        VcEntry& e = vcache_[VcKey{b.source, b.vertex_count, b.stride, b.source_stride}];
        if (e.valid && e.spot == spot) {
            ++frame_.vcache_hits;
            frame_.vcache_hit_bytes += b.Bytes();
            return vcache_base_ + e.offset;
        }
        frame_.vcache_misses += 1;
        frame_.vcache_copy_bytes += b.Bytes();
        const u64 at = vcache_next_;
        vcache_next_ += room;
        const std::shared_ptr<rhi::Buffer>& buffer = vertex_ring_->GetBuffer();
        b.CopyTo(buffer->Mapped().data() + vcache_base_ + at);  // from guest memory
        buffer->Flush(vcache_base_ + at, b.Bytes());               // (a no-op on coherent memory)
        e.paddr = b.source_paddr;
        e.bytes = static_cast<u32>(std::min<u64>(guest, 0xFFFFFFFFu));
        e.offset = at;
        e.spot = spot;
        e.valid = true;
        VcIndex(e);
        return vcache_base_ + at;
    }
    // (render2) An entry listed under every 4 KB page of guest memory it copies, once (VcDrop).
    void VcIndex(VcRange& r) {
        if (r.indexed || r.bytes == 0) return;
        r.indexed = true;
        for (u64 page = r.paddr >> 12; page <= (u64{r.paddr} + r.bytes - 1) >> 12; ++page) {
            vc_pages_[static_cast<u32>(page)].push_back(&r);
        }
    }
    // Guest memory [begin, begin + size) was written: the copies of it are no longer used (their room stays taken until
    // the next VcReset: a submitted draw may still read it).
    void VcDrop(u32 begin, u64 size) {
        const u64 end = u64{begin} + size;
        // (render2) The entries under the range's pages only (every entry is listed under the pages it copies, VcIndex):
        // the game flushes a few ranges a frame, and each one looked at every entry of both caches, 500-odd, 6.5 % of the
        // Moto's renderer in a quest. A range with more pages than there are entries is looked at the old way.
        const u64 first_page = begin >> 12, last_page = size == 0 ? first_page : (end - 1) >> 12;
        if (VcPagesOn() && last_page - first_page + 1 <= vcache_.size() + plcache_.size()) {
            if (size == 0) return;
            for (u64 page = first_page; page <= last_page; ++page) {
                const auto it = vc_pages_.find(static_cast<u32>(page));
                if (it == vc_pages_.end()) continue;
                for (VcRange* r : it->second) {
                    if (r->valid && u64{r->paddr} < end && begin < u64{r->paddr} + r->bytes) {
                        r->valid = false;
                        ++frame_.vcache_drops;
                    }
                }
            }
            return;
        }
        for (auto& [key, e] : vcache_) {
            if (e.valid && u64{e.paddr} < end && begin < u64{e.paddr} + e.bytes) {
                e.valid = false;
                ++frame_.vcache_drops;
            }
        }
        for (auto& [key, e] : plcache_) {
            if (e.valid && u64{e.paddr} < end && begin < u64{e.paddr} + e.bytes) {
                e.valid = false;
                ++frame_.vcache_drops;
            }
        }
    }
    // A pull draw's list and its triangle table (WritePullList, WritePullTriangles) are the same as long as the list in
    // guest memory is: kept in the vertex cache's room too, by the list's place, length, index size and topology, and
    // let go the same way (VcDrop, VcSpot, VcReset). The flip pass reads them there (its job's list and table words).
    struct PlKey {
        const u8* source = nullptr;
        u32 count = 0;
        u8 u16 = 0, topology = 0;
        bool operator==(const PlKey&) const = default;
    };
    struct PlKeyHash {
        size_t operator()(const PlKey& k) const {
            u64 h = reinterpret_cast<std::uintptr_t>(k.source) * 0x9E3779B97F4A7C15ull;
            h ^= (u64{k.count} << 16 | u64{k.u16} << 8 | k.topology) * 0xC2B2AE3D27D4EB4Full;
            return static_cast<size_t>(h ^ (h >> 31));
        }
    };
    struct PlEntry : VcRange {     // (VcRange: the list in guest memory, physical)
        u64 offset = 0;            // its list's words, then its table's, in the vertex ring's buffer
        u32 kept = 0;              // the triangles the table names (WritePullTriangles)
        u64 spot = 0;
    };
    static bool VcPagesOn() {  // (render2) MH4N_VC_PAGES=0: VcDrop looks at every entry, as before
        static const bool on = Render2On("MH4N_VC_PAGES");
        return on;
    }
    bool PlCacheable(const vertex::LoadedDraw& d) const {
        // (a deferred list is read as the guest has it: index_source, whose values LoadInto copied into `list` unchanged)
        return d.indices_deferred && d.index_source != nullptr && d.index_source_paddr != 0 &&
               pull_list_words_ != 0 && d.count * (d.index_source_u16 ? 2u : 1u) >= 16;
    }
    // The draw's list and table: those kept before, or written now into `room` bytes of the cache's room (the caller made
    // sure they are free). Sets pull_cached_list_word_ and pull_cached_table_word_; returns the triangles kept.
    u32 PlLookup(const vertex::LoadedDraw& d, u64 room) {
        const u32 bytes = d.count * (d.index_source_u16 ? 2u : 1u);
        const u64 spot = VcSpot(d.index_source, bytes);
        PlEntry& e = plcache_[PlKey{d.index_source, d.count, static_cast<u8>(d.index_source_u16 ? 1 : 0),
                                    static_cast<u8>(d.topology)}];
        if (!(e.valid && e.spot == spot)) {
            const u64 at = vcache_next_;
            vcache_next_ += room;
            const std::shared_ptr<rhi::Buffer>& buffer = vertex_ring_->GetBuffer();
            u8* out = buffer->Mapped().data() + vcache_base_ + at;
            WritePullList(d, out);
            const u32 kept = WritePullTriangles(d, reinterpret_cast<u32*>(out + 4 * u64{pull_list_words_}));
            buffer->Flush(vcache_base_ + at, 4 * (u64{pull_list_words_} + pull_table_words_));
            e.paddr = d.index_source_paddr;
            e.bytes = bytes;
            e.offset = at;
            e.kept = kept;
            e.spot = spot;
            e.valid = true;
            VcIndex(e);
            ++frame_.plcache_misses;
        } else {
            ++frame_.plcache_hits;
        }
        pull_cached_list_word_ = static_cast<u32>((vcache_base_ + e.offset) / 4);
        pull_cached_table_word_ = pull_cached_list_word_ + pull_list_words_;
        return e.kept;
    }

    // The room is full: the recording submitted, the GPU waited for (its draws may read any of it), the cache emptied.
    void VcReset() {
        FlushRecording();
        if (last_submit_ != 0) backend_->WaitIdle(last_submit_);
        vcache_.clear();
        plcache_.clear();
        vc_pages_.clear();
        vcache_next_ = 0;
        ++frame_.vcache_resets;
        EnsureRecording();
    }


    // the vertex cache (VcLookup): its room in the vertex ring's buffer, the next free byte there, its copies
    u64 vcache_bytes_ = 0, vcache_base_ = 0, vcache_next_ = 0;
    std::unordered_map<VcKey, VcEntry, VcKeyHash> vcache_;
    std::unordered_map<PlKey, PlEntry, PlKeyHash> plcache_;  // the pull draws' lists and tables there (PlLookup)
    std::unordered_map<u32, std::vector<VcRange*>> vc_pages_;  // (render2) both caches' entries by guest page (VcIndex)
