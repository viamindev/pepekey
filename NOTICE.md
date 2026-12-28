VoxKey includes [TinyASR](https://github.com/dkaraush/tinyasr/tree/39021c5372df3d311c9968583c60331e03ab097b) source and model files from commit 39021c5372df3d311c9968583c60331e03ab097b, GPL-3.0-or-later. See LICENSE and the upstream README for credits, including YODAS v3 and Silero VAD. The upstream Rust library and headers are in upstream/. VoxKey uses the en-ru-uk model for English and Russian.

Voice filtering uses [nnnoiseless](https://github.com/jneem/nnnoiseless) 0.5.2, based on RNNoise. See LICENSE-nnnoiseless. See Cargo.lock for pinned dependencies.
