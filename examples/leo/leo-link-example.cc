#include <fstream>

#include "ns3/core-module.h"
#include "ns3/mobility-module.h"
#include "ns3/leo-module.h"

using namespace ns3;

int main(int argc, char* argv[]) {
    const LeoLatLong SD_STATION(43.735, -96.62);
    const LeoLatLong AK_NP_STATION( 64.804, -147.5000);
    const uint16_t PORT = 10;

    CommandLine cmd;

    std::string orbitFile;
    std::string traceFile;
    std::string duration = "60s";
    std::string constellation = "TelesatGateway";

    // Setup values and parse arguments
    cmd.AddValue("orbitFile", "CSV file w/ orbit parameters", orbitFile);
    cmd.AddValue("traceFile", "Output file to store mobility trace in", traceFile);
    cmd.AddValue("duration", "Duration of simulation in seconds", duration);
    cmd.AddValue("constellation", "LEO constellation link settings name", constellation);

    cmd.Parse(argc, argv);

    LeoOrbitNodeHelper orbitHelper;
    LeoGndNodeHelper gndHelper;
    LeoChannelHelper channelHelper;

    NodeContainer satellites;
    NodeContainer test;
    NodeContainer groundStations;

    // Install orbiting nodes
    if (!orbitFile.empty()) {
        satellites = orbitHelper.Install(orbitFile);
    }

    else {
        std::cout << "I AM HERE\n";
        satellites = orbitHelper.Install({LeoOrbit(1000, 15, 1, 1)});
    }

    // Install ground nodes
    groundStations = gndHelper.Install(SD_STATION, AK_NP_STATION);

    // Set attributes of constellation's Channels
    channelHelper.SetConstellation(constellation);

    // Create netContainer to assign IP addresses for communication channel
    NetDeviceContainer netContainer = channelHelper.Install(satellites, groundStations);

    // Allocates internet stacks on to node(s)
    InternetStackHelper stack;

    // Setup stacks onto satellite and ground stations
    stack.Install(satellites);
    stack.Install(groundStations);

    std::cout << satellites.GetN() << "\n";

    Ipv4AddressHelper addressHelper;
    addressHelper.SetBase("10.1.1.0", "255.255.255.0");

    // Assign addresses to nodes in net container
    Ipv4InterfaceContainer interfaces = addressHelper.Assign(netContainer);
    
    // Create UDP server and client
    UdpEchoServerHelper udpServer(PORT);

    // UDP client will be one of the ground stations
    // UDP server will be a single satellite
    Ptr<Node> client = groundStations.Get(0);
    Ptr<Node> serverSat = satellites.Get(0);

    ApplicationContainer serverApps = udpServer.Install(serverSat);

    // Set start and end times to generate traffic for server
    serverApps.Start(Seconds(1));
    serverApps.Stop(Seconds(10));

    // Setup UDP client
    // TODO: Update these with overrideable values
    UdpEchoClientHelper udpClient(interfaces.GetAddress(1), PORT);
    udpClient.SetAttribute("MaxPackets", UintegerValue(1));
    udpClient.SetAttribute("Interval", TimeValue(Seconds(1)));
    udpClient.SetAttribute("PacketSize", UintegerValue(1024));

    ApplicationContainer clientApps = udpClient.Install(client);
    clientApps.Start(Seconds(2));
    clientApps.Stop(Seconds(10));
    

    Simulator::Run();
    Simulator::Destroy();
    /**/

    return 0;
}