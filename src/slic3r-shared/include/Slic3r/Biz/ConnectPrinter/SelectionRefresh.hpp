#pragma once

#include <cstddef>
#include <functional>
#include <utility>

namespace Slic3r::Biz::ConnectPrinter {

// Main-thread only. A list fetch already in flight when the project was
// created must not satisfy the new request. Only the number crosses threads.
class SelectionRefresh
{
public:
    void request(std::function<void(bool)> done)
    {
        ++m_generation;
        m_ready = std::move(done);
    }

    std::size_t ticket() const { return m_ready ? m_generation : 0; }

    void complete(std::size_t ticket, bool ok)
    {
        if (ticket && ticket == m_generation && m_ready)
            std::exchange(m_ready, {})(ok);
    }

private:
    std::size_t m_generation{0};
    std::function<void(bool)> m_ready;
};

} // namespace Slic3r::Biz::ConnectPrinter
