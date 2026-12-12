// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustictone;

simple AcousticToneObserver
{
    parameters:
        string radioModule;
        string dataRadioModule;
        string resultModule;
        @class(AcousticToneObserver);
    gates:
        input roundIn;
        output roundOut;
        input radioIn;
        output radioOut;
}
