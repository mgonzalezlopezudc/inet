//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.automotive.gateway;

//
// One fixed-priority processor in an electronic control unit (ECU).
// A packet at the in gate releases a foreground job. The original packet
// leaves through out after computation and FIFO output service.
//
// Periodic releases, packets on backgroundIn, and optionally linFrame
// notifications release background work without producing output. Smaller
// priority values run first, FIFO within a priority. A full buffer rejects
// the incoming job. Deadline misses are reported without cancelling work.
//
simple AutomotiveEcu
{
    parameters:
        double executionTime @unit(s) = default(0s); // CPU time per foreground release
        double deadline @unit(s) = default(0s); // Relative CPU completion deadline, zero disables
        int priority = default(0); // Foreground priority
        double backgroundExecutionTime @unit(s) = default(0s); // CPU time per background release
        double backgroundDeadline @unit(s) = default(0s); // Relative CPU completion deadline, zero disables
        int backgroundPriority = default(1);
        string backgroundSignalSourceModule = default(""); // Optional LIN bus or parent module of multiple buses emitting linFrame
        double period @unit(s) = default(0s); // Periodic background release interval, zero disables
        double startTime @unit(s) = default(0s); // Delay to first periodic release after each startup
        bool preemptive = default(true); // Resume interrupted jobs with their remaining CPU demand
        int capacity = default(16); // Maximum number of running and waiting jobs combined
        int outputCapacity = default(16); // Maximum number of completed packets including output service
        double outputTime @unit(s) = default(0s); // Per-packet output service, independent of CPU time
        @class(::inet::automotive::AutomotiveEcu);
        @display("i=block/process");
        @lifecycleSupport;
        @signal[ecuBusy](type=bool);
        @signal[ecuReleased](type=long); // Job ID with the foreground input packet in details, or null for background work.
        @signal[ecuPreempted](type=long);
        @signal[ecuCompleted](type=long);
        @signal[ecuSent](type=long);
        @signal[ecuDeadlineMissed](type=long);
        @signal[ecuDropped](type=long);
        @signal[ecuAborted](type=long);
        @signal[ecuResponseTime](type=simtime_t);
        @signal[ecuLatency](type=simtime_t);
        @statistic[ecuBusy](title="CPU utilization"; record=timeavg,vector; interpolationmode=sample-hold);
        @statistic[ecuReleased](record=count,vector);
        @statistic[ecuPreempted](record=count,vector);
        @statistic[ecuCompleted](record=count,vector);
        @statistic[ecuSent](record=count,vector);
        @statistic[ecuDeadlineMissed](record=count,vector);
        @statistic[ecuDropped](title="Jobs lost to input or output overflow"; record=count,vector);
        @statistic[ecuAborted](title="Jobs interrupted by shutdown or crash"; record=count,vector);
        @statistic[ecuResponseTime](title="Release to CPU completion"; unit=s; record=mean,max,vector);
        @statistic[ecuLatency](title="Foreground release to output"; unit=s; record=mean,max,vector);
    gates:
        input in;
        input backgroundIn @loose;
        output out;
}
