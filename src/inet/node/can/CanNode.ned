//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.node.can;

import inet.applications.contract.IApp;
import inet.common.MessageDispatcher;
import inet.common.packet.recorder.PcapRecorder;
import inet.linklayer.can.contract.ICanInterface;
import inet.networklayer.common.InterfaceTable;
import inet.node.base.NodeBase;
import inet.protocolelement.contract.IProtocolLayer;

//
// Lightweight CAN ECU network node containing InterfaceTable, optional
// PcapRecorder, generic IApp slots (defaulting to CanApp), MessageDispatchers,
// and one or more CanInterface submodules.
//
module CanNode extends NodeBase
{
    parameters:
        bool recordPcap = default(false);
        int numPcapRecorders = default(recordPcap ? 1 : 0);
        int numApps = default(0);
        int numCanInterfaces = default(1);
        pcapRecorder[*].pcapFile = default("${resultdir}/${configname}-#${runnumber}" + fullPath() + ".pcap");
        pcapRecorder[*].fileFormat = default("pcap");
        pcapRecorder[*].moduleNamePatterns = default("can[*]");
        pcapRecorder[*].sendingSignalNames = default("packetSentToLower");
        pcapRecorder[*].receivingSignalNames = default("packetReceivedFromLower");
        pcapRecorder[*].dumpProtocols = default("can");
        pcapRecorder[*].helpers = default("inet::can::CanSocketCanPcapRecorderHelper");
        *.interfaceTableModule = default(absPath(".interfaceTable"));
        @display("i=device/card");
    gates:
        inout cang[numCanInterfaces] @allowUnconnected;
    submodules:
        interfaceTable: InterfaceTable {
            @display("p=125,200;is=s");
        }
        pcapRecorder[numPcapRecorders]: PcapRecorder {
            @display("p=125,350;is=s");
        }
        app[numApps]: <default("CanApp")> like IApp {
            @display("p=450,100,row,150");
        }
        at: MessageDispatcher {
            @display("p=450,220;b=600,5");
        }
        isotp: <default("")> like IProtocolLayer if typename != "" {
            @display("p=450,290");
        }
        li: MessageDispatcher {
            @display("p=450,360;b=600,5");
        }
        can[sizeof(cang)]: <default("CanInterface")> like ICanInterface {
            @display("p=450,480,row,150");
        }
    connections allowunconnected:
        for i=0..numApps-1 {
            app[i].socketOut --> at.in++;
            app[i].socketIn <-- at.out++;
        }
        at.out++ --> li.in++ if !exists(isotp);
        li.out++ --> at.in++ if !exists(isotp);
        at.out++ --> isotp.upperLayerIn if exists(isotp);
        isotp.upperLayerOut --> at.in++ if exists(isotp);
        isotp.lowerLayerOut --> li.in++ if exists(isotp);
        li.out++ --> isotp.lowerLayerIn if exists(isotp);
        for i=0..sizeof(cang)-1 {
            li.out++ --> can[i].upperLayerIn;
            can[i].upperLayerOut --> li.in++;
            cang[i] <--> can[i].phys;
        }
}
