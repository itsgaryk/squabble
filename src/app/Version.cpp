#include "app/Version.h"

namespace app {

const std::string_view kVersion = SQUABBLE_VERSION;
const std::string_view kVersionDate = SQUABBLE_VERSION_DATE;

std::string RetVersionLine(std::string_view version, std::string_view date, bool german) {
    if (version.empty()) return {};
    std::string line = "Version " + std::string(version);
    if (date.size() != 10) return line;
    const std::string year(date.substr(0, 4));
    const int month = (date[5] - '0') * 10 + date[6] - '0', day = (date[8] - '0') * 10 + date[9] - '0';
    if (month < 1 || month > 12) return line;
    static constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                              "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    return line + " - " + std::to_string(day) +
           (german ? "." + std::to_string(month) + "." : std::string(" ") + kMonths[month - 1] + " ") + year;
}

}  // namespace app
