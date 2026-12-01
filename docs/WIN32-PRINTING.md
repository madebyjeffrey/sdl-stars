# Printing removed

The current SDL desktop client does not support map printing, PDF export or
physical-printer submission. File/Print Map, its page-grid dialog, printer DCs,
PDF output and spooler submission were removed in the 2.9 development line.

Cairo, Poppler and CUPS are no longer required by the build or tests. Printing
configuration environment variables are no longer read. The generic document
launcher remains for offline help.

Historical SDK record definitions and reserved command/resource numbers remain
for reference compatibility; they do not expose a printing operation. Game-file
layouts and turn generation are unchanged.

Validation: macOS SDL Debug build, 18 SDL unit tests, 33 host tests, the tutorial
checkpoint and 13 focused drawing/menu/ABI/build checks passed. Native and host
regression each matched all 519 checkpoint files with no differences. The
desktop executable no longer links Cairo, and CTest registers no printing tests.
