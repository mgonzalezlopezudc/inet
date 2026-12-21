//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.dtn;

import inet.common.SimpleModule;

// Generates or consumes opaque synthetic records in the wired bundle example.
simple BundleExampleEndpoint extends SimpleModule
{
    parameters:
        string role @enum("produce","consume","idle"); // Select whether this endpoint submits, consumes or ignores the example record.
        string destination = "dtn://sink/app"; // Endpoint ID targeted by the producer and registered by the consumer.
        string expectedSource = "dtn://sensor/"; // Source ID the producer checks on acceptance and the consumer checks on delivery.
        int lifetimeMs = default(40000); // Bundle lifetime in milliseconds from creation.
        double startTime @unit(s) = default(1s); // Simulation time for the first submission.
        string codedPayload = default(""); // Nonempty selects the single-record erasure example. The receiver verifies the reconstructed bytes against this value.
        string symbolOrder = default("012"); // Producer order of two data symbols (0,1) and optional XOR parity (2).
        string codedBatch = default(""); // Pipe-separated records in priority order, identical at producer and consumer.
        int symbolBudget = default(-1); // Predicted bundle slots across the route. -1 permits the entire batch.
        string forecastModules = default(""); // Ordered UDP convergence layers supplying single-contact forecasts for the producer.
        double forecastHopDelay @unit(s) = default(0s); // Assumed time from UDP submission to availability at the next hop.
        string batchSchedule @enum("complete","interleave") = default("complete"); // Complete each record first or send one symbol per record per round.
        @class(BundleExampleEndpoint);
        @display("i=maritime/dtn_endpoint");
    gates:
        output requestOut; // Submit a local record to the bundle agent.
        input resultIn; // Receive the local agent's admission result.
        output registrationOut; // Register the receiving service with the bundle agent.
        input consumerIn; // Receive the payload of a delivered bundle.
}
