// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.ais;

// Models a vessel reporting its motion over AIS. Select Class A or a Class B access
// profile and configure the mobility submodule. Enable the tracker to retain reports
// received from other vessels.
//
module AisVessel extends AisStationBase
{
    parameters:
        string profile @enum("classA","classBSo","classBCs") = default("classA"); // Station access profile controlling report scheduling and channel use.
        mac.profile = this.profile;
        radio.carrierSense = this.profile == "classBCs";
        @display("i=maritime/cargo");
}
