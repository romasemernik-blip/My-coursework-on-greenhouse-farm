#pragma once

#include <memory>
#include <utility>

// Qt parent widgets/containers assume ownership of objects passed to them.
// make_unique keeps construction exception-safe; release transfers ownership
// immediately to the Qt parent/container and avoids a second owning handle.
template <typename T, typename... Args>
T* make_parent_owned(Args&&... args) {
    return std::make_unique<T>(std::forward<Args>(args)...).release();
}
