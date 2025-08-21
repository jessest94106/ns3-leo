#include <fstream>

#include "ns3/core-module.h"
#include "ns3/mobility-module.h"
#include "ns3/leo-module.h"
#include "ns3/network-module.h"
#include "ns3/aodv-module.h"
#include "ns3/udp-server.h"

using namespace ns3;

Address remote;

// Trace sink for packet that was receieved. Outputs: current timestamp, trace context, packet's unique ID, sequence number, delay, and size of packet
static void
EchoRx (std::string context, Ptr<const Packet> packet)
{
  SeqTsHeader seqTs;
  Ptr<Packet> p = packet->Copy ();
  p->RemoveHeader (seqTs);

  std::cout << Simulator::Now () << ":" << context << ":" << packet->GetUid() << ":" << seqTs.GetSeq () << ":" << Simulator::Now () - seqTs.GetTs () << ":" << packet->GetSerializedSize() << "\n";
}

/*
// Trace sink for IP packet that was forwarded
static void
TraceIpForward (std::string context, const Ipv4Header &header, Ptr<const Packet> packet, uint32_t interface)
{
  if (header.GetDestination () == Ipv4Address::ConvertFrom (remote)) {
      std::cout << Simulator::Now () << ":" << context  << ":" << packet->GetUid () << ":" << interface << ":" << header.GetSource () << ":" << header.GetDestination () << "\n";
    }
}
*/

std::streambuf* coutbuf = std::cout.rdbuf();
std::ofstream out;

// Redirects output to given trace file
static void RedirectOutput(std::string traceFile) {
    out.open (traceFile);

    if (out.is_open ()) {
        std::cout << "Redirecting output to: " << traceFile  << "\n";
        std::cout.rdbuf(out.rdbuf());
    }
}

// Close output and restore std::cout
static void CloseOutput() {
    out.close();
    std::cout.rdbuf(coutbuf);
}

// Setup config traces
static void SetupConfig() {
    Config::Connect ("/NodeList/*/ApplicationList/*/$ns3::UdpEchoServer/Rx",
        MakeCallback (&EchoRx));

    //Config::Connect ("/NodeList/*/$ns3::Ipv4L3Protocol/UnicastForward",
    //    MakeCallback (&TraceIpForward));
}

int main(int argc, char* argv[]) {
    const LeoLatLong AK_STATION (51.399, 10.536);
    const uint16_t PORT = 10;
    const uint32_t NUM_GND_STATIONS = 20;
    const uint32_t MAX_PACKETS = 100;
    const uint32_t PACKET_SIZE = 1024;

    const Ipv4Mask MASK = "255.255.0.0";

    Time::SetResolution (Time::NS);

    CommandLine cmd;

    std::string orbitFile;
    std::string traceFile;
    double duration = 100;
    std::string constellation = "StarlinkGateway";

    // Setup values and parse arguments
    cmd.AddValue("orbitFile", "CSV file w/ orbit parameters", orbitFile);
    cmd.AddValue("traceFile", "Output file to store mobility trace in", traceFile);
    cmd.AddValue("duration", "Duration of simulation in seconds", duration);
    cmd.AddValue("constellation", "LEO constellation link settings name", constellation);
    cmd.AddValue("destOnly", "ns3::aodv::RoutingProtocol::DestinationOnly");

    cmd.Parse(argc, argv);

    // Helpers and containers
    LeoOrbitNodeHelper orbitHelper;
    LeoGndNodeHelper gndHelper;
    LeoChannelHelper channelHelper;

    NodeContainer satellites;
    NodeContainer groundStations;

    // Install orbiting nodes
    if (!orbitFile.empty()) {
        satellites = orbitHelper.Install(orbitFile);
    }

    else {
        // Hardcoded orbits
        satellites = orbitHelper.Install({
            LeoOrbit(1150.0, 53.0, 32, 50),
            LeoOrbit(1110.0, 53.8, 32, 50),
            LeoOrbit(1130.0, 74.0, 8, 50),
            LeoOrbit(1275.0, 81.0, 5, 75),
            LeoOrbit(1325.0, 70.0, 6, 75)});
    }

    // Setup ground station sources
    NodeContainer sources = gndHelper.Install(NUM_GND_STATIONS, NUM_GND_STATIONS);

    // Install ground nodes
    groundStations = gndHelper.Install(AK_STATION);
    sources.Add(groundStations);

    // Set attributes of constellation's Channels
    channelHelper.SetConstellation(constellation);

    // Create netContainer to assign IP addresses for communication channel
    NetDeviceContainer netContainer = channelHelper.Install(satellites, sources);

    // Allocates internet stacks on to node(s)
    InternetStackHelper stack;
    AodvHelper aodvHelper;

    aodvHelper.Set("EnableHello", BooleanValue (false));
    stack.SetRoutingHelper(aodvHelper);
 
    // Setup stacks onto satellite and ground stations
    stack.Install(satellites);
    stack.Install(sources);
    
    Ipv4AddressHelper addressHelper;
    addressHelper.SetBase("10.1.0.0", MASK);

    // Assign addresses to nodes in net container
    addressHelper.Assign(netContainer);

    // UDP echo client will be one of the ground stations
    // UDP echo server will be a single satellite
    Ptr<Node> client = groundStations.Get(0);
    Ptr<Node> serverSat = satellites.Get(0);

    // Create UDP echo server
    UdpEchoServerHelper udpServer(PORT);
    ApplicationContainer serverApps = udpServer.Install(serverSat);

    // Setup UDP echo client
    ApplicationContainer clientApps;
    remote = serverSat->GetObject<Ipv4> ()->GetAddress (1, 0).GetLocal ();
    UdpEchoClientHelper echoClient(remote, PORT);

    // Setup attributes for echo client
    echoClient.SetAttribute ("MaxPackets", UintegerValue (MAX_PACKETS));
    echoClient.SetAttribute ("Interval", TimeValue (Seconds (1.0)));
    echoClient.SetAttribute ("PacketSize", UintegerValue (PACKET_SIZE));

    clientApps.Add(echoClient.Install(client));

    // Setup tracing for data dump(s)
    SetupConfig();

    // Output client and server addresses
    std::cerr << "LOCAL =" << client->GetId () << std::endl;
    std::cerr << "REMOTE=" << serverSat->GetId () << ", addr=" << Ipv4Address::ConvertFrom (remote) << std::endl;

    // Setup output to tracefile, if specified
    RedirectOutput(traceFile);

    // Run simulation
    Simulator::Stop(Seconds(1000));
    Simulator::Run();
    Simulator::Destroy();

    // Closes output and restores std::cout to original state
    CloseOutput();

    return 0;
}