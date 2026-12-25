#include "VillageCrowd.h"

#include "VillageLayout.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>

namespace reality::sandbox
{

namespace
{

constexpr std::size_t kLanternBearers = 6; // The first villagers.

struct Walk
{
    double lane = 0.0; // Meters from the middle of the street.
    double speed = 1.0; // Meters per second.
};

// Every third one walks in the cross street. Numbers at random, kept as they were drawn.
constexpr Walk kWalks[] = {
    {1.656856635119766, 1.463765810476616},
    {-2.3394192885607481, 1.329941411386244},
    {-1.8221940044313669, 1.2794932875782252},
    {0.46260904613882303, 1.1367713128915058},
    {2.9351868205703795, 1.0085206409683452},
    {-0.98325521126389503, 0.95150154512375595},
    {2.1960129803046584, 1.3581511273048819},
    {-0.98329687211662531, 1.2304842264158653},
    {-2.1240659882314503, 1.1900795804103836},
    {0.8035003230907023, 1.3058106881333515},
    {1.2625862290151417, 1.4162735076621176},
    {1.2967200307175517, 1.0728643831564113},
    {-2.1618124167434871, 1.0266980204964056},
    {-0.30937716923654079, 1.0115680397721007},
    {-2.4167076456360519, 1.4831019569886847},
    {-0.38699580961838365, 1.4622038218425586},
    {-1.7571847722865641, 1.3299611490918324},
    {2.9261246239766479, 0.96565202265046546},
    {-0.97521512489765882, 1.4922381887678058},
    {-0.078415732830762863, 1.2755382072646171},
    {2.3245317195542157, 0.91768634004984051},
    {-1.41468770429492, 1.4417704279767349},
    {-2.0417992067523301, 1.1458180584013462},
    {0.28966942755505443, 1.5872305708937349},
};

} // namespace

std::vector<VillageMover> VillageCrowd::GetMovers()
{
    using Layout = VillageLayout;
    std::vector<VillageMover> movers;
    const glm::dvec3 axis(Layout::kWindmillX, 11.5, Layout::kWindmillZ + 3.0);
    movers.push_back({.tag = "Village.Sails", .start = axis, .end = axis, .speed = 0.7});

    for (std::size_t i = 0; i < std::size(kWalks); ++i)
    {
        const double lane = kWalks[i].lane;
        VillageMover walker;
        walker.tag = std::format("Village.Villager.{:02}", i);
        if (i % 3 != 2)
        {
            walker.start = {lane, 0.03, Layout::kStreetStart - 2.0};
            walker.end = {lane, 0.03, Layout::kStreetEnd + 4.0};
        }
        else
        {
            walker.start = {-Layout::kCrossHalfLength + 4.0, 0.03, Layout::kCrossing + lane};
            walker.end = {Layout::kCrossHalfLength - 4.0, 0.03, Layout::kCrossing + lane};
        }
        walker.speed = kWalks[i].speed;
        // All along the way, in both directions.
        const double step = static_cast<double>(i) * 0.381966;
        walker.phase = 2.0 * glm::length(walker.end - walker.start) * (step - std::floor(step));
        movers.push_back(walker);
        if (i < kLanternBearers)
        {
            walker.tag = std::format("Village.Lantern.{:02}", i);
            walker.offset = {0.42, 1.0, 0.45};
            movers.push_back(walker);
        }
    }
    return movers;
}

} // namespace reality::sandbox
