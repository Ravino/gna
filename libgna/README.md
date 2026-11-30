# libgna: open library for the Gaussian & Neural Accelerator

[![LGPL-2.1-or-later](https://img.shields.io/badge/license-lgpl_2.1_or_later-green.svg)](LICENSE)

The Gaussian & Neural Accelerator (GNA) is a low-power neural coprocessor for continuous inference at the edge,
aimed at always-on speech and audio workloads such as neural noise cancellation, while leaving the CPU free.

This library provides an API (Gna2) to run inference on GNA hardware, and a software execution mode on the CPU.
This copy adds support for GNA 3.5 and the `gnahw` hardware module, and works through the DRM driver `gna`
(see the repository root).

## Components

* GNA library
  * kernels (software emulation): GMM (Gaussian Mixture Model) and XNN (neural network)
  * gna-api (core library and API)
  * `build/hw_module` - the `gnahw` module for GNA 3.5
* samples (a minimal usage example)

## Build

See the repository README and `doc/USER_GUIDE.md`.

## License

Licensed under the [GNU Lesser General Public License v2.1 or later](LICENSE).

---
\* Other names and brands may be claimed as the property of others.
