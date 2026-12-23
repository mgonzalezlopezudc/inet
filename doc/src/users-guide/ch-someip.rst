.. _ug:cha:someip:

SOME/IP Service-Oriented Middleware
===================================

Every bus we studied so far — LIN, CAN, and FlexRay — operates on a
**signal-oriented** philosophy: sensors broadcast fixed numeric signals
(wheel speed, steering angle, door latch) cyclically onto the wire, whether or
not any ECU currently needs them. That model works wonderfully for small
control loops, yet it starts creaking loudly in modern **Software-Defined
Vehicles (SDVs)** equipped with Ethernet backbones, surround-view cameras,
navigation apps, and over-the-air (OTA) software updates.

Suppose a rear-view parking camera streams 50 Mbit/s of video, or an ADAS path
planner occasionally queries a map-matching microservice. Broadcasting every
possible data stream cyclically to everyone would saturate even a gigabit
backbone, and hard-coding static frame tables across 100 ECUs makes software
updates painfully brittle.

**SOME/IP (Scalable service-Oriented MiddlewarE over IP)** — standardized by
AUTOSAR — brings **Service-Oriented Architecture (SOA)** into the vehicle over
standard IP/UDP and IP/TCP. Instead of static frame tables, ECUs **offer**
named services, **discover** each other dynamically at runtime using
**SOME/IP Service Discovery (SOME/IP-SD)**, and exchange data only when a
client requests a method or subscribes to an event. This chapter explains the
theory behind SOME/IP and SOME/IP-SD and shows how to simulate service
discovery and RPC transactions in INET. For C++ implementation details, see
:doc:`/developers-guide/ch-automotive-extensions`.

.. _ug:sec:someip:theory:

Theoretical Foundations of SOME/IP
----------------------------------

Signal-Oriented vs. Service-Oriented Communication
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Understanding the leap from CAN/FlexRay to SOME/IP comes down to three
architectural differences:

- **Loose coupling**: In a signal-oriented bus, every sender and receiver is
  tightly bound to static frame IDs and bit offsets in a DBC or FIBEX file. In
  SOME/IP, a client only needs to know a logical **Service ID**, **Instance
  ID**, and **Interface Version** — it learns the provider's current IP address
  and UDP/TCP port dynamically at boot time.
- **On-demand bandwidth**: Data travels across the Ethernet backbone only when
  a client calls a method or holds an active subscription.
- **Structured communication patterns**: SOME/IP standardizes four clean
  interaction styles on top of a compact binary **16-byte header**:

  1. **Request / Response (RPC Method)**: A client sends a ``REQUEST`` carrying
     serialized arguments to a specific ``(Service ID, Method ID)`` and awaits a
     matching ``RESPONSE`` carrying the same ``(Client ID, Session ID)``.
  2. **Fire & Forget**: A one-way ``REQUEST_NO_RETURN`` command when the sender
     does not need a reply.
  3. **Events (Publish / Subscribe)**: Clients subscribe to an *Eventgroup*
     (e.g., detected radar objects); the server pushes ``NOTIFICATION`` packets
     only to active subscribers.
  4. **Fields**: State variables exposed by a service combining a *Getter*
     (RPC), an optional *Setter* (RPC), and a *Notifier* (event on change).

.. figure:: figures/someip_architecture_and_sd.png
   :align: center
   :width: 100%

   Why vehicles adopt Service-Oriented Architecture (A), the SOME/IP-SD
   unicast discovery, RPC echo, and TTL-expiry lifecycle modeled by
   :ned:`SomeIpApp` (B), and the standard 16-byte AUTOSAR SOME/IP header (C).

Wire Header Anatomy and Service Discovery (SOME/IP-SD)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Every SOME/IP packet begins with a compact **16-byte big-endian header**
(Panel C above):

- **Message ID (32 bits)**: ``Service ID`` (16 bits) + ``Method / Event ID``
  (16 bits).
- **Length (32 bits)**: Byte length from the Client ID field through the end
  of the payload (``8 + payloadBytes``).
- **Request ID (32 bits)**: ``Client ID`` (16 bits) + ``Session ID`` (16 bits,
  incremented per call to match replies to outstanding requests and reject
  stale or out-of-order responses).
- **Protocol / Interface / Message Type / Return Code (32 bits)**: Protocol
  version (``0x01``), interface major version, message type (``REQUEST = 0x00``,
  ``RESPONSE = 0x80``, ``NOTIFICATION = 0x02``, ``ERROR = 0x81``), and return
  code (``E_OK = 0x00``).

**SOME/IP-SD** is itself just a well-known SOME/IP service (``Service ID =
0xFFFF``, ``Method ID = 0x8100``, typically on UDP port ``30490``). It uses
control entries and endpoint options to manage service availability without
static IP/port tables:

- A client sends a **FindService** entry naming the desired ``(Service ID,
  Instance ID, Major Version)``.
- A matching provider replies with an **OfferService** entry carrying a finite
  **Time-To-Live (TTL)** in seconds and an **IPv4 Endpoint Option** advertising
  its transport protocol (UDP/TCP) and **Method Port** (e.g., UDP ``30501``).
- Once the offer's TTL expires (or the server stops), the client marks the
  service unavailable and triggers rediscovery — cleanly recovering if a
  zonal computer reboots or migrates to a backup IP/port.

.. _ug:sec:someip:inet-model:

SOME/IP Modeling in INET
------------------------

INET's SOME/IP model is enabled by the ``Someip`` feature and lives under
``inet.applications.someip``. It provides :ned:`SomeIpApp` (implementing
:ned:`IApp` with full node lifecycle support), modeling a
SOME/IP 1.0 service instance with unicast SOME/IP-SD discovery and a 32-bit
request/response echo RPC over IPv4 UDP.

Each :ned:`SomeIpApp` manages two distinct UDP sockets:

- A **discovery socket** bound to :par:`discoveryPort` (default ``30490``) for
  ``FindService`` and ``OfferService`` messages.
- A **method socket** bound to :par:`localPort` (default ``30500``) — the
  server advertises this port in its IPv4 Endpoint Option, and the client sends
  RPC calls from its own local port to the server's advertised endpoint.

Configuring a SOME/IP Client and Server
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Drop :ned:`SomeIpApp` onto any IPv4-capable :ned:`StandardHost` (or
:ned:`TsnDevice` / Ethernet ECU) connected over Ethernet or 10BASE-T1S:

.. code-block:: ini

   # Server (service provider)
   *.server.numApps = 1
   *.server.app[0].typename = "SomeIpApp"
   *.server.app[0].provider = true
   *.server.app[0].discoveryPort = 30490
   *.server.app[0].localPort = 30501
   *.server.app[0].serviceId = 0x1234
   *.server.app[0].instanceId = 1
   *.server.app[0].methodId = 1
   *.server.app[0].ttlSeconds = 1

   # Client (service consumer)
   *.client.numApps = 1
   *.client.app[0].typename = "SomeIpApp"
   *.client.app[0].provider = false
   *.client.app[0].discoveryAddress = "server"
   *.client.app[0].discoveryPort = 30490
   *.client.app[0].localPort = 30500
   *.client.app[0].serviceId = 0x1234
   *.client.app[0].instanceId = 1
   *.client.app[0].methodId = 1
   *.client.app[0].clientId = 1
   *.client.app[0].argument = 0x12345678
   *.client.app[0].startDelay = 10ms
   *.client.app[0].findInterval = 100ms
   *.client.app[0].rpcTimeout = 50ms

.. _ug:sec:someip:failure-modes:

Failure Modes, Lifecycle, and Statistics
----------------------------------------

Because automotive SOA networks must gracefully handle silent servers,
mismatched versions, expired offers, and ECU reboots, :ned:`SomeIpApp` lets you
exercise all five classic fault conditions cleanly:

1. **Nominal discovery & TTL renewal**: The client finds the server, completes
   an echo RPC, records ``rpcRoundTripTime``, waits until the ``ttlSeconds``
   offer expires (emitting ``serviceAvailable = false``), and automatically
   rediscovers the service.
2. **Silent provider (``suppressResponse = true``)**: Discovery succeeds
   (``serviceAvailable = true``), proving the provider is alive on port 30490,
   yet the RPC call times out after :par:`rpcTimeout` (recording ``rpcTimeout``).
3. **Instance or method mismatch**: A wrong :par:`instanceId` yields no offer
   (client retries ``FindService`` every :par:`findInterval`); a wrong
   :par:`methodId` passes discovery but times out on the RPC.
4. **Offer expiry mid-call**: If an offer's TTL expires *before*
   :par:`rpcTimeout`, the client aborts the pending call immediately at offer
   expiry rather than waiting for a dead endpoint.
5. **Lifecycle shutdown & restart**: Stopping or crashing the server via
   :ned:`ScenarioManager` closes both sockets cleanly; restarting the client
   cancels pending timeouts, withdraws availability, and starts fresh discovery.

.. note::

   **Current modeling scope**: :ned:`SomeIpApp` focuses on unicast IPv4 UDP
   discovery, exact single-instance version 1.0 matching, and one outstanding
   request/response echo per offer. Multicast SD phases, cyclic periodic offers,
   eventgroup publish/subscribe, TCP transport, and SOME/IP-TP segmentation are
   not yet modeled by this profile.

In Qtenv, attach :ned:`PacketExchangeCanvasVisualizer` watching ``packetSent``
and ``packetReceived`` on ``**.app[0]`` to draw live colored arcs between the
client laptop and server rack — and inspect the packet names to distinguish
SOME/IP-SD discovery offers from RPC requests and replies.

.. _ug:sec:someip:next:

Where to Go Next
----------------

You now know every individual in-vehicle communication layer in INET: LIN,
CAN/FD/XL + ISO-TP, FlexRay, 10BASE-T1S, Ethernet TSN, and SOME/IP. In a real
car, however, these networks do not live in isolation — an emergency command
crosses **gateways**, competes for **CPU time on real-time ECUs**, carries
**DBC/LDF-encoded physical signals**, and connects to the outside world.
Chapter :doc:`ch-automotive-platform` brings all the pieces together into a
complete connected vehicle architecture.
