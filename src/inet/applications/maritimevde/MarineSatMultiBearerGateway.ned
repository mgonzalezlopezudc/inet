// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

// Adds allocated SAT as the last choice after the existing UDP/TER policy.
simple MarineSatMultiBearerGateway extends MarineMultiBearerGateway
{
    parameters:
        int satDestinationId;
        int maxSatRecordBytes @unit(B) = default(217B);
        int satHistoryCapacity = default(16);
        string satAvailability; // Sorted half-open local contact windows.
        @class(MarineSatMultiBearerGateway);
        @signal[satSubmitted](type=long);
        @signal[satCompletionResult](type=long);
    gates:
        input satSocketIn;
        output satSocketOut;
}
