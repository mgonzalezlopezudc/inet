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

# Keep the two channel paths distinguishable in the Qtenv canvas.
*.display-string = "bgb=580,232,#f7f9fc,#526987,1"
*.configuration.display-string = "p=75,45;i=block/cogwheel"
*.starA.display-string = "p=305,198;i=device/hub;t=Channel A,r,#2263a4"
*.starB.display-string = "p=305,48;i=device/hub;t=Channel B,r,#007f75"
*.node[*].channelA$o.channel.display-string = "ls=#2263a4,2"
*.tap[*].port$o[*].channel.display-string = "ls=#2263a4,2"
*.starA.branch$o[*].channel.display-string = "ls=#2263a4,2"
*.node[*].channelB$o.channel.display-string = "ls=#007f75,2"
*.starB.branch$o[*].channel.display-string = "ls=#007f75,2"
