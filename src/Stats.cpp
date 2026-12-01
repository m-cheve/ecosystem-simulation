#include "ecosim/Stats.hpp"

#include <ios>
#include <locale>
#include <ostream>

namespace ecosim {

namespace {

/// Saves the formatting state of a stream and restores it on destruction,
/// even if writing throws (a stream with exceptions() enabled).
class FormatGuard {
public:
    explicit FormatGuard(std::ostream& out)
        : out_(out),
          flags_(out.flags()),
          precision_(out.precision()),
          width_(out.width()),
          locale_(out.getloc()) {}

    ~FormatGuard() {
        out_.flags(flags_);
        out_.precision(precision_);
        out_.width(width_);
        out_.imbue(locale_);
    }

    FormatGuard(const FormatGuard&) = delete;
    FormatGuard& operator=(const FormatGuard&) = delete;

private:
    std::ostream& out_;
    std::ios_base::fmtflags flags_;
    std::streamsize precision_;
    std::streamsize width_;
    std::locale locale_;
};

} // namespace

void writeCsvHeader(std::ostream& out) {
    out << "time,agents,food,meanEnergy,meanSpeed,meanPerception\n";
}

void writeCsvRow(std::ostream& out, double time, const PopulationStats& stats) {
    const FormatGuard guard(out);

    // Set the whole format, not just the parts we care about: flags left by
    // the caller (showpos, hex, a pending setw, a French locale whose decimal
    // separator is ',') would otherwise corrupt the CSV.
    out.imbue(std::locale::classic());
    out.flags(std::ios_base::fixed | std::ios_base::dec);
    out.precision(3);
    out.width(0);

    out << time << ','
        << stats.agentCount << ','
        << stats.foodCount << ','
        << stats.meanEnergy << ','
        << stats.meanSpeed << ','
        << stats.meanPerception << '\n';
}

} // namespace ecosim
