# Chord recognition benchmark (see README.md in this folder).
add_executable(mbox_chord_bench ChordBench.cpp)
target_link_libraries(mbox_chord_bench PRIVATE mbox::theory)
