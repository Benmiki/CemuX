#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>

// A short, bounded history of actual SDL acceleration samples. The Wii Remote
// guest can poll slower than SDL; keep a transient available for a guest read.
// This does not alter sensor fusion or the ordinary VPAD motion stream.
class VirtualRemoteAcceleration
{
public:
    using Vec = std::array<float, 3>;
    struct Reading { Vec acc{}; float speed{}; bool valid{}; };
    void push(uint64_t now, Vec v)
    {
        if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2])) return;
        if (m_count && (now < m_latest || now - m_latest > 1000000000ULL)) reset();
        if (m_count && now == m_latest) return;
        const float delta = m_count ? distance(v, m_previous) : 0.f;
        m_previous = v; m_latest = now;
        m_samples[m_next] = {now, v, delta};
        m_next = (m_next + 1) % m_samples.size();
        m_count = std::min(m_count + 1, m_samples.size());
    }
    Reading read(uint64_t now) const
    {
        if (!m_count || now < m_latest || now - m_latest > 100000000ULL) return {};
        Reading out{m_previous, 0.f, true};
        float best = std::abs(magnitude(m_previous)-1.f);
        for (size_t i=0; i<m_count; ++i)
        {
            const auto& s=m_samples[i];
            if (now < s.time || now-s.time > 33000000ULL) continue;
            out.speed=std::max(out.speed,s.delta);
            const float score=std::abs(magnitude(s.acc)-1.f);
            // Avoid extending normal gravity noise or changing static tilt.
            if (score > .15f && score > best) { best=score; out.acc=s.acc; }
        }
        return out;
    }
    void reset() { m_count=0; m_next=0; m_latest=0; m_previous={}; }
private:
    struct Sample { uint64_t time{}; Vec acc{}; float delta{}; };
    static float magnitude(Vec a) { return std::hypot(a[0],a[1],a[2]); }
    static float distance(Vec a, Vec b) { return magnitude({a[0]-b[0],a[1]-b[1],a[2]-b[2]}); }
    std::array<Sample,64> m_samples{};
    size_t m_count{},m_next{};
    uint64_t m_latest{};
    Vec m_previous{};
};
