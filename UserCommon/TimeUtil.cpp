#include "UserCommon/TimeUtil.h"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace UserCommon_206825176_319089256 {

std::string make_timestamp_suffix_utc() {
    using namespace std::chrono;

    const auto now   = system_clock::now();
    const auto secs  = time_point_cast<seconds>(now);
    const auto nsec  = duration_cast<nanoseconds>(now - secs).count(); // 0..999,999,999

    std::time_t tt = system_clock::to_time_t(secs);
    std::tm tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &tt);
#else
    gmtime_r(&tt, &tm);
#endif

    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y%m%d-%H%M%S")
        << '-' << std::setw(9) << std::setfill('0') << nsec;
    return oss.str();
}

} // namespace UserCommon_206825176_319089256
