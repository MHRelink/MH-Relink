    // (render2) the keys PrepareAccelerated found ready, by their hash (a pipeline never leaves the provider), and the
    // handle of the draw being prepared when its key is one of them (DrawDesc::ready)
    struct ReadyKey {
        u64 sig = 0;
        PipelineHandle handle;
        bool valid = false;
    };
    static constexpr size_t kReadyKeys = 4096;
    std::vector<ReadyKey> ready_keys_ = std::vector<ReadyKey>(kReadyKeys);
    const PipelineHandle* ready_handle_ = nullptr;
    u64 ready_frag_serial_ = 1;  // the fragment key's changes so far (DrawImpl: FragmentKeyHash)
    u64 fragment_hash_serial_ = 0, fragment_hash_ = 0;  // (FragmentKeyHash: the fragment key's hash, by its serial)
    u64 FragmentKeyHash(const fragment::FragmentKey& key, u64 serial) {
        if (serial == 0) return fragment::HashKey(key);
        if (serial != fragment_hash_serial_) {
            fragment_hash_ = fragment::HashKey(key);
            fragment_hash_serial_ = serial;
        }
        return fragment_hash_;
    }
    static bool ReadyKeysOn() {
        static const bool on = Render2On("MH4N_READY_KEYS");
        return on;
    }
    // MH4N_READY_KEYS_CHECK=1 (a debugging aid): each slot keeps its whole key too, and a draw whose hash finds a slot is
    // compared with it in full (the fragment key's 280 bytes included); one that differs is counted
    // (ready_key_mismatches), its first ones logged, and prepared as without the slot.
    std::vector<PipelineKey> ready_check_keys_ = [] {
        const char* v = std::getenv("MH4N_READY_KEYS_CHECK");
        return std::vector<PipelineKey>(v != nullptr && *v == '1' ? kReadyKeys : 0);
    }();
    u64 ready_key_checks_ = 0, ready_key_mismatches_ = 0;
    bool ReadyKeyMismatch(size_t index, const PipelineKey& key) {
        if (ready_check_keys_.empty()) return false;
        ++ready_key_checks_;
        if (ready_check_keys_[index] == key) return false;
        if (++ready_key_mismatches_ <= 8) {
            MH4N_LOG(Warning, kLog, "MH4N_READY_KEYS_CHECK: a draw's key hash found a ready key that is another key (slot {}, "
                                    "hash {:016x} against {:016x}; {} of {} checks)", index, key.Hash(),
                     ready_check_keys_[index].Hash(), ready_key_mismatches_, ready_key_checks_);
        }
        return true;
    }
