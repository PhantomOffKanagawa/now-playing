#pragma once
/** Bytes of the second stack BearSSL runs on (stack_thunk.cpp), static. The Arduino core's 6400 are too few for the ECDSA P-384 certificate chain
 *  of Spotify's picture servers, which takes up to 6400 and a little more (the API's RSA chain up to 5600); the log line "TLS stack used N of M bytes" (fetch.cpp, spotify.cpp) says what a connection took. */
#define ARTPANEL_TLS_STACK 8192
