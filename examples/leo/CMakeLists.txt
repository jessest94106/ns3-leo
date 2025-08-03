build_example(
  NAME leo-orbit
  SOURCE_FILES leo-circular-orbit-tracing-example.cc
  LIBRARIES_TO_LINK
    ${libcore}
    ${libleo}
    ${libmobility}
)

build_example(
  NAME leo-link
  
)