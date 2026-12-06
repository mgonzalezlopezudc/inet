[General]
network = inet.showcases.flexray.FlexRayShowcase
sim-time-limit = 240ms
simtime-resolution = fs
seed-set = 0

*.configuration.schedule = xmldoc("../../examples/flexray/passive.xml")
*.node[0].clock.oscillator.driftRate = -100ppm
*.node[1].clock.oscillator.driftRate = 100ppm
*.node[0].initiallyAwake = true
*.node[*].initiallyAwake = false
*.node[0].host.initiallyAwake = true
*.node[0].host.wakeupChannels = "A"
*.node[0].host.coldstarter = true
*.node[1].host.coldstarter = true
*.node[0].host.runAt = 12ms
*.node[1].host.runAt = 13ms
*.node[2].host.runAt = 13.5ms
*.node[0].host.staticSlot = 3
*.node[1].host.dynamicSlot = 87
