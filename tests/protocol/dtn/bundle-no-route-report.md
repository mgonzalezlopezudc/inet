# No-known-route deletion over UDP

The [native fixture](BundleNoRouteReport.test) sends a whole BPv7
bundle over UDP to a relay with a static route table. The sensor,
relay, and receiver run on three IPv4 hosts connected by PPP links.
The sensor also runs a BPA that consumes administrative reports.
The relay registers its local service and enables the optional
`deleteOnNoKnownRoute` policy except in the default-behavior control.

The offered subject has source `dtn://sensor/`, creation time
1000 ms, sequence 0, and a 2000 ms lifetime. It arrives at the relay
at simulation time 0.201 s. For reason 6 the generated report
asserts deletion at DTN time 1201 ms. The fixture checks its
consumer indication and independently specified CBOR payload,
including the subject identity and timestamp. The report reaches
the source on the relay's reverse UDP contact.

| Case | Stimulus | Expected result |
|---|---|---|
| 0 | Missing route and two identical offers. | One reason 6 report, one deleted subject, and one replay suppression. |
| 1 | Missing route with the policy disabled. | Retention until expiry, followed by one reason 1 report at DTN time 3001 ms. |
| 2 | Missing route and no deletion-report request. | Deletion without a report. |
| 3 | Missing route with report generation disabled. | Deletion without a report. |
| 4 | Configured route with a later contact. | Forwarding and one delivery at the remote service. |
| 5 | Destination is the relay's registered service. | Local delivery. |
| 6 | Remote administrative bundle with no route. | No routing deletion. The administrative bundle expires. |
| 7 | Missing route with deletion reporting requested and the status-time flag clear. | One reason 6 report without a timestamp. |
| 8 | The subject consumes the only identity slot. | Deletion succeeds and report admission is refused. |

Seed 0 passed all nine scenarios with the debug and release INET
libraries. The generated run artifacts are under
`/opt/workspace-opt/inet-no-route-test.o2ivyR`.
