#include <algorithm>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>
import stars.controls;

namespace controls {
namespace {
constexpr int extentLimit = 0x3fffffff;
int Extent(std::int64_t value) { return static_cast<int>(std::clamp<std::int64_t>(value, 0, extentLimit)); }
void Validate(int gap, Insets p) {
    if (gap < 0 || p.left < 0 || p.top < 0 || p.right < 0 || p.bottom < 0)
        throw std::invalid_argument("Negative layout spacing");
}
bool Active(const LayoutItem &item) {
    return !item.fCollapseHidden || (item.control.FAlive() &&
        (win32::GetWindowLongPtrA(item.control.Hwnd(), win32::GWL_STYLE) & win32::WS_VISIBLE));
}
int Main(ControlSize size, Axis axis) { return axis == Axis::horizontal ? size.dx : size.dy; }
int Cross(ControlSize size, Axis axis) { return axis == Axis::horizontal ? size.dy : size.dx; }
ControlSize Size(int main, int cross, Axis axis) { return axis == Axis::horizontal ? ControlSize{main, cross} : ControlSize{cross, main}; }
RECT Inner(RECT rc, Insets p) {
    if (rc.right < rc.left || rc.bottom < rc.top) throw std::invalid_argument("Negative layout extent");
    const auto left = std::min(rc.right, rc.left + std::min(p.left, rc.right - rc.left));
    const auto top = std::min(rc.bottom, rc.top + std::min(p.top, rc.bottom - rc.top));
    return {left, top, std::max(left, rc.right - std::min(p.right, rc.right - left)),
                      std::max(top, rc.bottom - std::min(p.bottom, rc.bottom - top))};
}
int Total(const std::vector<int> &rg, int gap) {
    return Extent(std::accumulate(rg.begin(), rg.end(), std::int64_t{0}) +
                  static_cast<std::int64_t>(gap) * (rg.empty() ? 0 : rg.size() - 1));
}
// Shrink towards explicit minima. Below the total minimum, preserve minima and
// let the owning viewport clip/scroll. Weighted growth stops at each maximum.
void Distribute(std::vector<int> &sizes, const std::vector<int> &minimum,
                const std::vector<int> &maximum, const std::vector<int> &weights, int available) {
    std::int64_t delta = static_cast<std::int64_t>(available) - Total(sizes, 0);
    if (delta < 0) {
        std::int64_t capacity = 0, used = 0;
        for (std::size_t i = 0; i < sizes.size(); ++i) capacity += sizes[i] - minimum[i];
        const auto remove = std::min(-delta, capacity);
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            const auto part = capacity ? remove * (sizes[i] - minimum[i]) / capacity : 0;
            sizes[i] -= static_cast<int>(part); used += part;
        }
        for (std::size_t i = 0; i < sizes.size() && used < remove; ++i)
            if (sizes[i] > minimum[i]) { --sizes[i]; ++used; }
        return;
    }
    while (delta > 0) {
        std::int64_t weight = 0, used = 0;
        for (std::size_t i = 0; i < sizes.size(); ++i)
            if (sizes[i] < maximum[i]) weight += weights[i];
        if (!weight) break;
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            const auto part = std::min<std::int64_t>(maximum[i] - sizes[i], delta * weights[i] / weight);
            sizes[i] += static_cast<int>(part); used += part;
        }
        delta -= used;
        for (std::size_t i = 0; i < sizes.size() && delta > 0; ++i)
            if (weights[i] > 0 && sizes[i] < maximum[i]) { ++sizes[i]; --delta; }
    }
}
struct Tracks { std::vector<int> sizes, minimum, maximum, weights; };
Tracks MakeTracks(const std::vector<GridTrack> &rg) {
    Tracks tracks;
    for (const auto &track : rg) {
        tracks.sizes.push_back(track.minimum); tracks.minimum.push_back(track.minimum);
        tracks.maximum.push_back(extentLimit); tracks.weights.push_back(track.stretch);
    }
    return tracks;
}
}
StackLayout::StackLayout(Axis axis, std::vector<LayoutItem> rg, int gap, Insets padding, Alignment alignment)
    : axis(axis), rgItem(std::move(rg)), gap(gap), padding(padding), alignment(alignment) { Validate(gap, padding); }
ControlSize StackLayout::Measure(ControlSize available) const {
    const auto rg = rgItem;
    const auto direction = axis;
    const auto p = padding;
    const auto spacing = gap;
    std::vector<int> sizes;
    int cross = 0;
    available = {Extent(static_cast<std::int64_t>(available.dx) - p.left - p.right),
                 Extent(static_cast<std::int64_t>(available.dy) - p.top - p.bottom)};
    for (const auto &item : rg) if (Active(item)) {
        const auto size = item.Measure(available);
        sizes.push_back(Main(size, direction)); cross = std::max(cross, Cross(size, direction));
    }
    const auto size = Size(Total(sizes, spacing), cross, direction);
    return {Extent(static_cast<std::int64_t>(size.dx) + p.left + p.right),
            Extent(static_cast<std::int64_t>(size.dy) + p.top + p.bottom)};
}
void StackLayout::Arrange(RECT rc) const {
    const auto rg = rgItem;
    const auto direction = axis;
    const auto align = alignment;
    const auto spacing = gap;
    const auto inner = Inner(rc, padding);
    const ControlSize available{inner.right - inner.left, inner.bottom - inner.top};
    std::vector<LayoutItem> active;
    std::vector<ControlSize> measured;
    Tracks tracks;
    int offset = 0;
    for (const auto &item : rg) if (Active(item)) {
        const auto size = item.Measure(available);
        active.push_back(item); measured.push_back(size);
        tracks.sizes.push_back(Main(size, direction)); tracks.minimum.push_back(Main(item.minimum, direction));
        tracks.maximum.push_back(Main(item.maximum, direction)); tracks.weights.push_back(item.stretch);
    }
    Distribute(tracks.sizes, tracks.minimum, tracks.maximum, tracks.weights,
               Extent(static_cast<std::int64_t>(Main(available, direction)) -
                      static_cast<std::int64_t>(spacing) * (active.empty() ? 0 : active.size() - 1)));
    for (std::size_t i = 0; i < active.size(); ++i) {
        const auto cross = std::clamp(align == Alignment::stretch ? Cross(available, direction) : Cross(measured[i], direction),
                                      Cross(active[i].minimum, direction), Cross(active[i].maximum, direction));
        const auto spare = std::max(0, Cross(available, direction) - cross);
        const auto start = align == Alignment::end ? spare : align == Alignment::center ? spare / 2 : 0;
        if (direction == Axis::horizontal)
            active[i].Arrange({inner.left + offset, inner.top + start, inner.left + offset + tracks.sizes[i], inner.top + start + cross});
        else active[i].Arrange({inner.left + start, inner.top + offset, inner.left + start + cross, inner.top + offset + tracks.sizes[i]});
        offset = Extent(static_cast<std::int64_t>(offset) + tracks.sizes[i] + spacing);
    }
}
GridLayout::GridLayout(std::vector<GridTrack> rows, std::vector<GridTrack> columns,
                       std::vector<GridCell> cells, int gap, Insets padding)
    : rgRow(std::move(rows)), rgColumn(std::move(columns)), rgCell(std::move(cells)), gap(gap), padding(padding) {
    Validate(gap, padding);
    for (const auto &track : rgRow) if (track.minimum < 0 || track.stretch < 0) throw std::invalid_argument("Invalid grid row");
    for (const auto &track : rgColumn) if (track.minimum < 0 || track.stretch < 0) throw std::invalid_argument("Invalid grid column");
    for (const auto &cell : rgCell)
        if (cell.row < 0 || cell.column < 0 || static_cast<std::size_t>(cell.row) >= rgRow.size() || static_cast<std::size_t>(cell.column) >= rgColumn.size())
            throw std::out_of_range("Grid cell");
}
ControlSize GridLayout::Measure(ControlSize available) const {
    const auto cells = rgCell;
    const auto p = padding;
    const auto spacing = gap;
    auto rows = MakeTracks(rgRow), columns = MakeTracks(rgColumn);
    available = {Extent(static_cast<std::int64_t>(available.dx) - p.left - p.right), Extent(static_cast<std::int64_t>(available.dy) - p.top - p.bottom)};
    for (const auto &cell : cells) if (Active(cell.item)) {
        const auto size = cell.item.Measure(available);
        columns.sizes[cell.column] = std::max(columns.sizes[cell.column], size.dx);
    }
    Distribute(columns.sizes, columns.minimum, columns.maximum, columns.weights,
        Extent(static_cast<std::int64_t>(available.dx) - static_cast<std::int64_t>(spacing) * (columns.sizes.empty() ? 0 : columns.sizes.size() - 1)));
    for (const auto &cell : cells) if (Active(cell.item)) {
        const auto size = cell.item.Measure({columns.sizes[cell.column], available.dy});
        rows.sizes[cell.row] = std::max(rows.sizes[cell.row], size.dy);
    }
    return {Extent(static_cast<std::int64_t>(Total(columns.sizes, spacing)) + p.left + p.right),
            Extent(static_cast<std::int64_t>(Total(rows.sizes, spacing)) + p.top + p.bottom)};
}
void GridLayout::Arrange(RECT rc) const {
    const auto cells = rgCell;
    const auto spacing = gap;
    const auto inner = Inner(rc, padding);
    auto rows = MakeTracks(rgRow), columns = MakeTracks(rgColumn);
    const ControlSize available{inner.right - inner.left, inner.bottom - inner.top};
    for (const auto &cell : cells) if (Active(cell.item)) {
        const auto size = cell.item.Measure(available);
        columns.sizes[cell.column] = std::max(columns.sizes[cell.column], size.dx);
        columns.minimum[cell.column] = std::max(columns.minimum[cell.column], cell.item.minimum.dx);
        rows.minimum[cell.row] = std::max(rows.minimum[cell.row], cell.item.minimum.dy);
    }
    Distribute(columns.sizes, columns.minimum, columns.maximum, columns.weights,
        Extent(static_cast<std::int64_t>(available.dx) - static_cast<std::int64_t>(spacing) * (columns.sizes.empty() ? 0 : columns.sizes.size() - 1)));
    for (const auto &cell : cells) if (Active(cell.item)) {
        const auto size = cell.item.Measure({columns.sizes[cell.column], available.dy});
        rows.sizes[cell.row] = std::max(rows.sizes[cell.row], size.dy);
    }
    Distribute(rows.sizes, rows.minimum, rows.maximum, rows.weights,
        Extent(static_cast<std::int64_t>(available.dy) - static_cast<std::int64_t>(spacing) * (rows.sizes.empty() ? 0 : rows.sizes.size() - 1)));
    for (const auto &cell : cells) if (Active(cell.item)) {
        int x = inner.left, y = inner.top;
        for (int i = 0; i < cell.column; ++i) x += columns.sizes[i] + spacing;
        for (int i = 0; i < cell.row; ++i) y += rows.sizes[i] + spacing;
        cell.item.Arrange({x, y, x + std::min(columns.sizes[cell.column], cell.item.maximum.dx),
                               y + std::min(rows.sizes[cell.row], cell.item.maximum.dy)});
    }
}
}
