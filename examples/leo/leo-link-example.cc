#include <fstream>

#include "ns3/core-module.h"
#include "ns3/mobility-module.h"
#include "ns3/leo-module.h"
#include "ns3/network-module.h"
#include "ns3/aodv-module.h"
#include "ns3/udp-server.h"
#include "ns3/node-list.h"
#include <cmath>

using namespace ns3;

Address remote;

// Trace sink for packet that was receieved. Outputs: current timestamp, trace context, packet's unique ID, sequence number, delay, and size of packet
static uint32_t NodeIdFromContext(const std::string& ctx) {
  auto p1 = ctx.find("/NodeList/");    // assumes standard path
  p1 += 10;
  auto p2 = ctx.find('/', p1);
  return static_cast<uint32_t>(std::stoul(ctx.substr(p1, p2 - p1)));
}

static void EchoRx (std::string context, Ptr<const Packet> packet)
{
  SeqTsHeader seqTs;
  Ptr<Packet> p = packet->Copy ();
  p->RemoveHeader (seqTs);

  std::cout << Simulator::Now () << ":" << context << ":" << packet->GetUid() << ":" << seqTs.GetSeq () << ":" << Simulator::Now () - seqTs.GetTs () << ":" << packet->GetSerializedSize() << "\n";
}

static inline double Dot(const ns3::Vector& a, const ns3::Vector& b) {
  return a.x*b.x + a.y*b.y + a.z*b.z;
}
static inline ns3::Vector Normalize(const ns3::Vector& v) {
  double L = v.GetLength();
  return (L > 0) ? ns3::Vector(v.x/L, v.y/L, v.z/L) : ns3::Vector();
}
static inline double Clamp(double x, double lo, double hi) {
  return std::max(lo, std::min(hi, x));
}

static void SampleGroundAttachment(ns3::NodeContainer grounds,
                                   Ptr<ns3::Node> sat, double periodSec, double fcHz)
{
  constexpr double c = 299792458.0;
  for (uint32_t i = 0; i < grounds.GetN(); ++i) {
    auto g = grounds.Get(i);
    auto gmm = g->GetObject<ns3::MobilityModel>();
    auto smm = sat->GetObject<ns3::MobilityModel>();
    ns3::Vector gpos=gmm->GetPosition(), gvel=gmm->GetVelocity();
    ns3::Vector spos=smm->GetPosition(), svel=smm->GetVelocity();

    ns3::Vector r = ns3::Vector(spos.x-gpos.x, spos.y-gpos.y, spos.z-gpos.z);
    double R = r.GetLength();
    ns3::Vector rhat = (R>0)? ns3::Vector(r.x/R, r.y/R, r.z/R) : ns3::Vector();
    ns3::Vector up; { double L=gpos.GetLength(); up=(L>0)? ns3::Vector(gpos.x/L,gpos.y/L,gpos.z/L):ns3::Vector(); }
    double el = std::asin(std::max(-1.0,std::min(1.0, rhat.x*up.x + rhat.y*up.y + rhat.z*up.z))) * 180.0/M_PI;
    ns3::Vector vrel = ns3::Vector(svel.x-gvel.x, svel.y-gvel.y, svel.z-gvel.z);
    double v_rad = vrel.x*rhat.x + vrel.y*rhat.y + vrel.z*rhat.z;
    double fD = -v_rad * (fcHz / c);

    std::cout << ns3::Simulator::Now()
      << ":GND " << g->GetId() << " -> SAT " << sat->GetId()
      << "; R_km:" << R*1e-3 << "; elev_deg:" << el
      << "; v_rad_mps:" << v_rad << "; fD_Hz@" << fcHz*1e-9 << "GHz:" << fD << "\n";
  }
  ns3::Simulator::Schedule(ns3::Seconds(periodSec),
                           &SampleGroundAttachment, grounds, sat, periodSec, fcHz);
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
    // UDP echo server will be a single satellite
    Ptr<Node> client = groundStations.Get(0);
    Ptr<Node> serverSat = satellites.Get(0);
    double fcHz = 12e9;
    Simulator::ScheduleNow(&SampleGroundAttachment, client, serverSat, 1.0, fcHz);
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