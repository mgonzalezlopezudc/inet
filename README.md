# INET Framework for OMNEST/OMNeT++

[INET](https://inet.omnetpp.org) is an open-source network simulation framework for [OMNEST/OMNeT++](https://omnetpp.org). It provides wired and wireless protocol models, physical-layer models, and applications. Check that the models and results are valid for your simulation scenario.

## Getting started

1. Follow the [installation instructions](INSTALL.md).
2. Run an [example](examples), follow a [tutorial](tutorials), or explore a [showcase](showcases).
3. Define your topology in NED and configure its parameters in `omnetpp.ini`. You can reuse existing modules without writing C++. [INET User's Guide](doc/src/users-guide/index.rst)

To extend a protocol, work under `src/inet` and run `make makefiles` after adding source files. To connect external interfaces, enable the `Emulation` feature in the IDE or with `inet_featuretool`, then run `make makefiles`. [Developer's Guide](doc/src/developers-guide/index.rst) · [Contributor documentation](doc/project/README.md)

[GitHub Actions](https://github.com/inet-framework/inet/actions) shows the Linux, macOS, and Windows builds and scheduled tests. For per-change test results on `master`, see the merge queue run that landed the commit. [Release changes](WHATSNEW) · [Changes in development](doc/whatsnew) · [Contributors](CREDITS.md)
