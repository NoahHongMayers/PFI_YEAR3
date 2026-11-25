
#ifndef MUTEX_H
#define MUTEX_H

#include <mutex>

class Mutex {
private:
    std::mutex mutex;

public:
    void take() {
        mutex.lock();
    }

    void release() {
        mutex.unlock();
    }
};

#endif