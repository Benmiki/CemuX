// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <cstddef>
#include <memory>
#include <mutex>
#include <utility>

class EmulatedController;
class VPADController;

namespace input::gamepad_link {
// The physical controller table stays intact; only the primary GamePad view is overlaid.
template<class Pad> class Session {
public:
    template<class Factory> bool Reconcile(bool connected, Factory factory) {
        std::shared_ptr<Pad> cached;
        {
            std::lock_guard lock(mutex);
            if (!connected) return std::exchange(active, false);
            if (active) return false;
            cached = pad;
        }
        if (!cached) cached = factory();
        if (!cached) return false;
        std::lock_guard lock(mutex);
        if (!pad) pad = std::move(cached);
        active = true;
        return true;
    }
    std::shared_ptr<Pad> Get(size_t index = 0) const {
        std::lock_guard lock(mutex);
        return !index && active ? pad : nullptr;
    }
    bool Owns(const std::shared_ptr<Pad>& value) const {
        std::lock_guard lock(mutex);
        return value && value == pad;
    }
    void Replace(std::shared_ptr<Pad> value) {
        std::lock_guard lock(mutex);
        pad = std::move(value);
    }
    void Clear() {
        std::lock_guard lock(mutex);
        active = false;
        pad.reset();
    }
private:
    mutable std::mutex mutex;
    std::shared_ptr<Pad> pad;
    bool active{};
};

std::shared_ptr<VPADController> ActivePad(size_t index = 0);
bool IsRuntimePad(const std::shared_ptr<EmulatedController>& pad);
}
