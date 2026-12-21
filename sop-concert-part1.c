#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "discography.h"

#define ERR(source) (perror(source), fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), exit(EXIT_FAILURE))

void usage(char* pname)
{
    fprintf(stderr, "USAGE: %s a s n\n", pname);
    fprintf(stderr, "1 <= a <= %d; s > 0; n > 0\n", MAX_ALBUMS);
    exit(EXIT_FAILURE);
}

void ms_sleep(unsigned int milli)
{
    struct timespec ts;
    ts.tv_sec = milli / 1000;
    ts.tv_nsec = (long)(milli % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) == -1) {
        if (errno != EINTR)
            ERR("nanosleep");
    }
}

typedef struct {
    discography_t* discography;
    unsigned int seed;
    pthread_t tid;
} concert_t;

void* worker(void* arg)
{
    concert_t* concert = (concert_t*)arg;

    int indx_album = rand_r(&concert->seed) % concert->discography->album_count;
    album_t* rand_album = &concert->discography->albums[indx_album];

    int indx_song = rand_r(&concert->seed) % rand_album->song_count;
    song_t* rand_song = &rand_album->songs[indx_song];

    int time_of_playing = rand_r(&concert->seed) % (MAX_DURATION - MIN_DURATION + 1) + MIN_DURATION;

    printf("Singing '%s' from '%s'\n", rand_song->title, rand_album->title);
    ms_sleep(time_of_playing);
    printf("Finished '%s' from '%s'\n", rand_song->title, rand_album->title);
    return NULL;
}

int main(int argc, char* argv[])
{
    if (argc != 4)
        usage(argv[0]);
    int a = atoi(argv[1]);  // albums
    int s = atoi(argv[2]);  // stages
    int n = atoi(argv[3]);  // songs per stage
    if (a < 1 || a > MAX_ALBUMS || s <= 0 || n <= 0)
        usage(argv[0]);

    concert_t concert;
    concert.discography = load_discography(a);
    if (concert.discography == NULL)
        ERR("load_discography");
    concert.seed = 1;

    if (pthread_create(&concert.tid, NULL, worker, &concert) != 0) {
        fprintf(stderr, "pthread_create error\n");
        free_discography(concert.discography);
        return EXIT_FAILURE;
    }

    if (pthread_join(concert.tid, NULL) != 0) {
        fprintf(stderr, "pthread_join error\n");
        free_discography(concert.discography);
        return EXIT_FAILURE;
    }
    
    free_discography(concert.discography);
    return EXIT_SUCCESS;
}
