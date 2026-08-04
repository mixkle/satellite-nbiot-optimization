# Third-party software

The paper bundled at the repository root describes the research artifact but is not a third-party software dependency. Cite that paper separately as described in the root `README.md`. The software citations and revisions below document the simulation frameworks on which Section 5 is built; citing the research paper does not replace any citation required by these upstream projects.

## PSM and MSG3

- ns-3 release: 3.32.
- LENA-NB: TU Dortmund Communication Networks Institute, based on ns-3.32. The exact source commit used by these two snapshots has not yet been recovered.
- Winner+ propagation extension: `https://github.com/tudo-cni/ns3-propagation-winner-plus`. The exact source commit has not yet been recovered.
- LENA-NB reference: P. Jorke, T. Gebauer, and C. Wietfeld, "From LENA to LENA-NB: Implementation and Performance Evaluation of NB-IoT and Early Data Transmission in ns-3," Workshop on ns-3, 2022.

## ACB

- ns-3 source revision: `4059af204`, upstream `https://gitlab.com/nsnam/ns-3-dev.git`.
- SNS3 satellite revision: `4badf507`, upstream `https://github.com/sns3/sns3-satellite.git`.
- SNS3 traffic revision: `e860df1`, upstream `https://github.com/sns3/traffic.git`.
- SNS3 stats revision: `c78eaf6`, upstream `https://github.com/sns3/stats.git`.
- SNS3 data revision: `4200675`, upstream `https://github.com/sns3/sns3-data.git`.

## Licensing note

Do not remove or replace upstream copyright notices. The ns-3 root declares GPL-2.0-only, while the SNS3 satellite README declares GPLv3 and some individual source headers mention GPLv2. This discrepancy must be resolved with the upstream licensing metadata or maintainers before assigning one license to the combined ACB snapshot.
