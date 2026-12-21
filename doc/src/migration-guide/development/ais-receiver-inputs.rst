AIS follows receiver connections for tuning and sensing
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In custom operational stations, connect the A and B listening paths to
``AisMac.receiveIn[0]`` and ``AisMac.receiveIn[1]`` respectively. The MAC
uses these paths for regional tuning, carrier sensing and radio mode
changes. Each path must start at an ``AisTunableRadio`` or a subclass.

For the scripted profile, configure ``radioPortModule`` with a port whose
``receiveOut[0]`` and ``receiveOut[1]`` lead back to the A and B radios.
This permits direct test injection at a MAC input. The supplied ports
already satisfy these requirements.
