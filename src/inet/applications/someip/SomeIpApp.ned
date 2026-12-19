//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.someip;

import inet.common.SimpleModule;
import inet.applications.contract.IApp;

//
// One SOME/IP 1.0 service instance, unicast discovery and a 32-bit echo method
// over IPv4 UDP. A client finds its configured provider, calls the advertised
// endpoint once per offer and repeats discovery after expiration. Only one
// call can be outstanding. The provider can suppress replies to model failure.
//
simple SomeIpApp extends SimpleModule like IApp
{
    parameters:
        @class(SomeIpApp);
        @display("i=block/app");
        @lifecycleSupport;
        bool provider = default(false); // True for a server.
        string discoveryAddress = default(""); // Client-side unicast SD peer address or module name.
        int discoveryPort = default(30490); // Local and remote UDP port for discovery.
        int localPort = default(30500); // Local method port. Servers advertise this port.
        int serviceId = default(0x1234); // Concrete service ID.
        int instanceId = default(1); // Concrete service instance.
        int methodId = default(1); // Echo method ID.
        int clientId = default(1); // Client part of the RPC request ID.
        int argument = default(42); // Unsigned 32-bit echo argument.
        int ttlSeconds = default(1); // Finite lifetime of a discovery entry in seconds.
        double startDelay @unit(s) = default(10ms); // Time from start until the first FindService.
        double findInterval @unit(s) = default(100ms); // Delay between unsuccessful discoveries.
        double rpcTimeout @unit(s) = default(50ms); // Maximum wait for a matching echo response.
        bool suppressResponse = default(false); // Drop RPC replies while still advertising the service.
        double stopOperationTimeout @unit(s) = default(2s); // Time allowed to close both sockets.
        double stopOperationExtraTime @unit(s) = default(-1s); // Extra shutdown delay after both sockets close.
        @signal[packetSent](type=inet::Packet);
        @signal[packetReceived](type=inet::Packet);
        @signal[serviceAvailable](type=bool); // True on accepting an offer, false on expiry or shutdown.
        @signal[rpcRoundTripTime](type=simtime_t); // Time from sending a request to accepting its reply.
        @signal[rpcTimeout](type=long); // Timed-out RPC session number.
        @statistic[packetSent](record=count);
        @statistic[packetReceived](record=count);
        @statistic[serviceAvailable](record=count,vector);
        @statistic[rpcRoundTripTime](unit=s; record=count,vector);
        @statistic[rpcTimeout](record=count,vector);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
