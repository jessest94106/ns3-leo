#include <fstream>

#include "ns3/core-module.h"
#include "ns3/mobility-module.h"
#include "ns3/leo-module.h"

using namespace ns3;

int main(int argc, char* argv[]) {
    const LeoLatLong SD_STATION(43.735, -96.62);
    const LeoLatLong AK_NP_STATION( 64.804, -147.5000);

    CommandLine cmd;

    std::string orbitFile;
    std::string traceFile;
    std::string duration = "60s";

    // Setup values and parse arguments
    cmd.AddValue("orbitFile", "CSV file w/ orbit parameters", orbitFile);
    cmd.AddValue("traceFile", "Output file to store mobility trace in", traceFile);
    cmd.AddValue("duration", "Duration of simulation in seconds", duration);

    cmd.Parse(argc, argv);

    LeoOrbitNodeHelper orbitHelper;
    LeoGndNodeHelper gndHelper;
    LeoChannelHelper channelHelper;

    NodeContainer satellites;
    NodeContainer groundStations;

    // Install orbiting nodes
    if (!orbitFile.empty()) {
        orbitHelper.Install(orbitFile);
    }

    else {
        orbitHelper.Install({LeoOrbit(1000, 15, 1, 1)});
    }

    // Install ground nodes
    groundStations = gndHelper.Install(SD_STATION, AK_NP_STATION);

    return 0;
}