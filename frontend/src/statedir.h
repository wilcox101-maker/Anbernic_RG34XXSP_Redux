#ifndef REDUX_STATEDIR_H
#define REDUX_STATEDIR_H

/* Where Redux keeps its settings (never the Roms card).
   Stock: the data partition. ReduxOS (mainline): /var/lib/redux (S4; the frontend user needs write
   access there, set up by the image). Desktop builds pass their own /tmp paths. */
#if defined(REDUX_PLATFORM_STOCK)
#define REDUX_STATE_DIR "/mnt/data/redux"
#elif defined(REDUX_PLATFORM_MAINLINE)
#define REDUX_STATE_DIR "/var/lib/redux"
#endif

#endif
