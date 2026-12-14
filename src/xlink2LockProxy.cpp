#include "xlink2/xlink2LockProxy.h"

#include <thread/seadMutex.h>

namespace xlink2 {
template <typename T>
LockProxy<T>::~LockProxy() = default;

template <typename T>
void LockProxy<T>::lock()
{
    mLock.lock();
}

template <typename T>
void LockProxy<T>::unlock()
{
    mLock.unlock();
}

template class LockProxy<sead::Mutex>;
template class LockProxy<sead::SpinLock>;
}  // namespace xlink2