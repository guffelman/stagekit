#include "stagekit/formats/event_list.hpp"

#include <algorithm>
#include <array>

namespace stagekit {
namespace {

enum Table : std::size_t { Events, Staffs, Cuts, Values, Floats, Ints, Texts, TableCount };

constexpr std::array<std::size_t, TableCount> kRowSizes{0xB0, 0x50, 0x50, 0x40, 4, 4, 1};
constexpr std::size_t kHeaderSize = 0x40;
constexpr std::size_t kNameSize = 32;
constexpr std::size_t kStaffNameSize = 8;
constexpr std::size_t kMostStaff = 20;
constexpr std::size_t kMostFlags = 3;
constexpr std::size_t kTextUnit = 8;
constexpr std::uint32_t kFlagsPerEvent = 2;
constexpr std::int32_t kNone = -1;

struct Kept {
    Table table;
    std::uint32_t type;
    std::size_t rows;
    std::size_t count = 1;
};

class EventWriter {
public:
    explicit EventWriter(ByteView before) {
        if (before.empty()) {
            return;
        }
        const Reader in(before);
        for (std::size_t table = 0; table < TableCount; ++table) {
            const auto count = in.at<std::uint32_t>(table * 8 + 4);
            tables_[table].putBytes(
                in.slice(in.at<std::uint32_t>(table * 8), count * kRowSizes[table]));
        }
        flags_ = static_cast<std::uint32_t>(kFlagsPerEvent * rows(Events) + rows(Staffs) +
                                            rows(Cuts) + rows(Values));
    }

    void add(const GameEvent& event) {
        const std::uint32_t own = flags_;
        flags_ += kFlagsPerEvent;
        const auto firstStaff = static_cast<std::uint32_t>(rows(Staffs));
        if (event.staff.size() > kMostStaff) {
            fail("the scene '{}' has more than {} parts", event.name, kMostStaff);
        }
        numberCuts(event);
        for (std::size_t staff = 0; staff < event.staff.size(); ++staff) {
            add(event.staff[staff], staff);
        }
        Writer& out = tables_[Events];
        const auto index = static_cast<std::uint32_t>(rows(Events));
        out.putFixedText(event.name, kNameSize);
        out.put<std::uint32_t>(index);
        out.fill(8);
        for (std::uint32_t staff = 0; staff < kMostStaff; ++staff) {
            out.put<std::uint32_t>(staff < event.staff.size() ? firstStaff + staff : 0);
        }
        out.put<std::uint32_t>(event.staff.size());
        out.put<std::uint32_t>(own);
        out.put<std::uint32_t>(own + 1);
        putFlags(out, event.end);
        out.fill(0x1C);
    }

    [[nodiscard]] Bytes take() {
        Writer header, body;
        for (std::size_t table = 0; table < TableCount; ++table) {
            header.put<std::uint32_t>(kHeaderSize + body.size());
            header.put<std::uint32_t>(rows(static_cast<Table>(table)));
            body.putBytes(tables_[table].view());
        }
        header.fill(kHeaderSize - header.size());
        header.putBytes(body.view());
        return header.take();
    }

private:
    [[nodiscard]] std::size_t rows(Table table) const {
        return tables_[table].size() / kRowSizes[table];
    }

    void numberCuts(const GameEvent& event) {
        cutFlags_.clear();
        for (const EventStaff& staff : event.staff) {
            ++flags_;
            std::vector<std::uint32_t>& cuts = cutFlags_.emplace_back(staff.cuts.size());
            for (std::size_t cut = 0; cut < cuts.size(); ++cut) {
                cuts[cut] = flags_++;
                flags_ += static_cast<std::uint32_t>(staff.cuts[cut].values.size());
            }
        }
    }

    void putFlags(Writer& out, const std::vector<CutId>& cuts) const {
        if (cuts.size() > kMostFlags) {
            fail("a scene can wait for {} parts at once, not {}", kMostFlags, cuts.size());
        }
        for (std::size_t index = 0; index < kMostFlags; ++index) {
            if (index < cuts.size()) {
                out.put<std::uint32_t>(cutFlags_.at(cuts[index].staff).at(cuts[index].cut));
            } else {
                out.put<std::int32_t>(kNone);
            }
        }
    }

    void add(const EventStaff& staff, std::size_t at) {
        Writer& out = tables_[Staffs];
        const auto index = static_cast<std::uint32_t>(rows(Staffs));
        out.putFixedText(staff.name, kStaffNameSize);
        out.fill(0x1C);
        out.put<std::uint32_t>(index);
        out.put<std::uint32_t>(cutFlags_[at].front() - 1);
        out.put(staff.kind);
        out.put<std::uint32_t>(rows(Cuts));
        out.fill(0x1C);
        for (std::size_t cut = 0; cut < staff.cuts.size(); ++cut) {
            add(staff.cuts[cut], cutFlags_[at][cut], cut + 1 == staff.cuts.size());
        }
    }

    void add(const EventCut& cut, std::uint32_t flag, bool last) {
        Writer& out = tables_[Cuts];
        const auto index = static_cast<std::int32_t>(rows(Cuts));
        out.putFixedText(cut.name, kNameSize);
        out.fill(4);
        out.put<std::int32_t>(index);
        putFlags(out, cut.after);
        out.put<std::uint32_t>(flag);
        out.put<std::int32_t>(cut.values.empty() ? kNone : static_cast<std::int32_t>(rows(Values)));
        out.put<std::int32_t>(last ? kNone : index + 1);
        out.fill(0x10);
        for (std::size_t value = 0; value < cut.values.size(); ++value) {
            add(cut.values[value], value + 1 == cut.values.size());
        }
    }

    Kept keep(float value) {
        tables_[Floats].put<float>(value);
        return {Floats, 0, 1};
    }
    Kept keep(const Vec3& value) {
        tables_[Floats].put(value);
        return {Floats, 1, 3};
    }
    Kept keep(int value) {
        tables_[Ints].put<std::int32_t>(value);
        return {Ints, 3, 1};
    }
    Kept keep(const std::string& value) {
        const std::size_t size = (value.size() / kTextUnit + 1) * kTextUnit;
        tables_[Texts].putFixedText(value, size);
        return {Texts, 4, size, size};
    }
    template <typename Item>
    Kept keep(const std::vector<Item>& list) {
        Kept all{Floats, 0, 0, list.size()};
        for (const Item& item : list) {
            const Kept one = keep(item);
            all.type = one.type;
            all.rows += one.rows;
        }
        return all;
    }

    void add(const EventValue& value, bool last) {
        const Kept kept = std::visit([this](const auto& held) { return keep(held); }, value.value);
        const auto index = static_cast<std::int32_t>(rows(Values));
        Writer& out = tables_[Values];
        out.putFixedText(value.name, kNameSize);
        out.put<std::int32_t>(index);
        out.put<std::uint32_t>(kept.type);
        out.put<std::uint32_t>(rows(kept.table) - kept.rows);
        out.put<std::uint32_t>(kept.count);
        out.put<std::int32_t>(last ? kNone : index + 1);
        out.fill(0xC);
    }

    std::array<Writer, TableCount> tables_;
    std::vector<std::vector<std::uint32_t>> cutFlags_;
    std::uint32_t flags_ = 0;
};

}  // namespace

Bytes addEvents(ByteView eventList, const std::vector<GameEvent>& events) {
    EventWriter out(eventList);
    std::ranges::for_each(events, [&](const GameEvent& event) { out.add(event); });
    return out.take();
}

}  // namespace stagekit
