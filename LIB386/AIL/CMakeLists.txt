add_library(ail)

if (${SOUND_BACKEND} STREQUAL "null")
    add_subdirectory(NULL)
elseif (${SOUND_BACKEND} STREQUAL "3ds")
    if(NOT PLATFORM_BACKEND STREQUAL "3ds")
        message(FATAL_ERROR "SOUND_BACKEND=3ds requires PLATFORM_BACKEND=3ds.")
    endif()
    target_sources(ail PRIVATE NULL/SOUND_NULL_BACKEND.CPP SDL/SAMPLE.CPP SDL/VOC_HEADER.CPP
        SDL/STREAM.CPP SDL/WAV_STREAM.CPP SDL/WAV_DECODE.CPP SDL/stb_vorbis.c
        3DS/AUDIO_DEVICE.CPP 3DS/AUDIO_THREAD.CPP)
    if(MVIDEO_BACKEND STREQUAL "smacker")
        target_sources(ail PRIVATE NULL/VIDEO_AUDIO_NULL.CPP)
    endif()
    target_compile_definitions(ail PRIVATE LBA2_AIL_3DS=1)
    target_include_directories(ail PRIVATE $ENV{DEVKITPRO}/libctru/include)
elseif (${SOUND_BACKEND} STREQUAL "miles")
    add_subdirectory(MILES)
elseif (${SOUND_BACKEND} STREQUAL "sdl" OR ${SOUND_BACKEND} STREQUAL "xaudio2")
    # xaudio2: the same sound rules over an XAudio2 transport, for the UWP build.
    add_subdirectory(SDL)
endif ()
