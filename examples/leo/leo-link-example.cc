#include <fstream>

#include "ns3/core-module.h"
#include "ns3/mobility-module.h"
#include "ns3/leo-module.h"
#include "ns3/network-module.h"
#include "ns3/aodv-module.h"
#include "ns3/udp-server.h"

using namespace ns3;

Address remote;

static void
EchoRx (std::string context, Ptr<const Packet> packet)
{
  SeqTsHeader seqTs;
  Ptr<Packet> p = packet->Copy ();
  p->RemoveHeader (seqTs);

  std::cout << Simulator::Now () << ":" << context << ":" << packet->GetUid() << ":" << seqTs.GetSeq () << ":" << Simulator::Now () - seqTs.GetTs () << std::endl;
}

static void
TraceIpForward (std::string context, const Ipv4Header &header, Ptr<const Packet> packet, uint32_t interface)
{
  if (header.GetDestination () == Ipv4Address::ConvertFrom (remote))
    {
      std::cout << Simulator::Now () << ":" << context  << ":" << packet->GetUid () << ":" << interface << ":" << header.GetSource () << ":" << header.GetDestination () << std::endl;
    }
}

int main(int argc, char* argv[]) {
    const LeoLatLong AK_STATION (51.399, 10.536);

    const uint16_t PORT = 10;

    Time::SetResolution (Time::NS);

    CommandLine cmd;

    std::string orbitFile;
    std::string traceFile;
    std::string duration = "60s";
    std::string constellation = "StarlinkGateway";

    // Setup values and parse arguments
    cmd.AddValue("orbitFile", "CSV file w/ orbit parameters", orbitFile);
    cmd.AddValue("traceFile", "Output file to store mobility trace in", traceFile);
    cmd.AddValue("duration", "Duration of simulation in seconds", duration);
    cmd.AddValue("constellation", "LEO constellation link settings name", constellation);
    cmd.AddValue("destOnly", "ns3::aodv::RoutingProtocol::DestinationOnly");

    cmd.Parse(argc, argv);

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

    NodeContainer sources = gndHelper.Install(20, 20);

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
    addressHelper.SetBase("10.1.0.0", "255.255.0.0");

    // Assign addresses to nodes in net container
    addressHelper.Assign(netContainer);

    // UDP client will be one of the ground stations
    // UDP server will be a single satellite
    Ptr<Node> client = groundStations.Get(0);
    Ptr<Node> serverSat = satellites.Get(0);

    // Create UDP server
    UdpEchoServerHelper udpServer(PORT);
    ApplicationContainer serverApps = udpServer.Install(serverSat);

    ApplicationContainer clientApps;
    remote = serverSat->GetObject<Ipv4> ()->GetAddress (1, 0).GetLocal ();
    UdpEchoClientHelper echoClient(remote, PORT);

    echoClient.SetAttribute ("MaxPackets", UintegerValue (100));
    echoClient.SetAttribute ("Interval", TimeValue (Seconds (1.0)));
    echoClient.SetAttribute ("PacketSize", UintegerValue (1024));

    clientApps.Add(echoClient.Install(client));

    Config::Connect ("/NodeList/*/ApplicationList/*/$ns3::UdpEchoServer/Rx",
  		   MakeCallback (&EchoRx));

    //Config::Connect ("/NodeList/*/$ns3::Ipv4L3Protocol/UnicastForward",
	//	       MakeCallback (&TraceIpForward));

    std::cerr << "LOCAL =" << client->GetId () << std::endl;
    std::cerr << "REMOTE=" << serverSat->GetId () << ",addr=" << Ipv4Address::ConvertFrom (remote) << std::endl;


    Simulator::Stop(Seconds(1000));
    Simulator::Run();
    Simulator::Destroy();

    return 0;
}