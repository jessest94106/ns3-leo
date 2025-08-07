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
  SOURCE_FILES leo-link-example.cc
  LIBRARIES_TO_LINK
    ${libcore}
    ${libleo}
    ${libmobility}
    ${libpoint-to-point}
)

build_example(
  NAME leo-bulk-send
  SOURCE_FILES leo-bulk-send-example.cc
  LIBRARIES_TO_LINK
    ${libcore}
    ${libleo}
    ${libmobility}
    ${libaodv}
)

build_example(
  NAME leo-delay
  SOURCE_FILES leo-delay-tracing-example.cc
  LIBRARIES_TO_LINK
    ${libcore}
    ${libleo}
    ${libmobility}
    ${libaodv}
)