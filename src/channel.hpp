#include <memory>
#include <deque>
#ifndef __wasm__
#include <mutex>
#include <condition_variable>
#include <chrono>
#endif

// Copies share the queue. A closed channel drains outstanding messages first.
template<class T> class Channel {
    struct State {
        std::deque<T> values;
        bool closed=false;
#ifndef __wasm__
        std::mutex mutex;
        std::condition_variable ready;
#endif
    };
    std::shared_ptr<State> state=std::make_shared<State>();
public:
    bool send(T value) const {
#ifndef __wasm__
        std::lock_guard<std::mutex> guard(state->mutex);
#endif
        if(state->closed) return false;
        state->values.push_back(std::move(value));
#ifndef __wasm__
        state->ready.notify_one();
#endif
        return true;
    }
    void close() const {
#ifndef __wasm__
        std::lock_guard<std::mutex> guard(state->mutex);
#endif
        state->closed=true;
#ifndef __wasm__
        state->ready.notify_all();
#endif
    }
    std::optional<T> receive(u64 milliseconds) const {
#ifndef __wasm__
        std::unique_lock<std::mutex> guard(state->mutex);
        if(milliseconds>86400000) panic("channel_timeout_exceeds_one_day");
        state->ready.wait_for(guard,std::chrono::milliseconds(milliseconds),[this]{
            return state->closed||!state->values.empty();
        });
#endif
        if(state->values.empty()) return {};
        auto result=std::move(state->values.front());
        state->values.pop_front();
        return result;
    }
};
