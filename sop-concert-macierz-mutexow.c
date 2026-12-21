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
    pthread_mutex_t** mutexes;
} concert_t;

typedef struct {
    int stage_id;
    concert_t* concert;
    pthread_t stage_tid;
    unsigned int seed;
    int n;
} stage_t;

void* worker(void* arg)
{
    stage_t* stage = (stage_t*)arg;
    for (int i = 0; i < stage->n; i++) {
        int indx_album = rand_r(&stage->seed) % stage->concert->discography->album_count;
        album_t* rand_album = &stage->concert->discography->albums[indx_album];

        int indx_song = rand_r(&stage->seed) % rand_album->song_count;
        song_t* rand_song = &rand_album->songs[indx_song];

        int time_of_playing = rand_r(&stage->seed) % (MAX_DURATION - MIN_DURATION + 1) + MIN_DURATION;

        pthread_mutex_lock(&stage->concert->mutexes[indx_album][indx_song]);
        printf("[%d] Singing '%s' from '%s'\n", stage->stage_id, rand_song->title, rand_album->title);
        ms_sleep(time_of_playing);
        printf("[%d] Finished '%s' from '%s'\n", stage->stage_id, rand_song->title, rand_album->title);
        pthread_mutex_unlock(&stage->concert->mutexes[indx_album][indx_song]);
    }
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
    stage_t* stages = malloc(sizeof(stage_t) * s);
    if (stages == NULL)
        ERR("load_discography");
    for (int i = 0; i < s; i++) {
        stages[i].stage_id = i + 1;
        stages[i].seed = i + 1;
        stages[i].n = n;
        stages[i].concert = &concert;
    }
    concert.mutexes = malloc(sizeof(pthread_mutex_t*) * concert.discography->album_count);
    if (concert.mutexes == NULL)
        ERR("malloc");
    // Dla kazdego albumu tworzymy tablice mutexow jego piosenek
    for (int i = 0; i < concert.discography->album_count; i++) {
        int song_count = concert.discography->albums[i].song_count;
        concert.mutexes[i] = malloc(sizeof(pthread_mutex_t) * song_count);
        if (concert.mutexes[i] == NULL)
            ERR("malloc");
        for (int j = 0; j < song_count; j++) {
            if (pthread_mutex_init(&concert.mutexes[i][j], NULL) != 0) {
                fprintf(stderr, "pthread_mutex_init error\n");
                exit(EXIT_FAILURE);
            }
        }
    }
    for (int i = 0; i < s; i++) {
        if (pthread_create(&stages[i].stage_tid, NULL, worker, &stages[i]) != 0) {
            fprintf(stderr, "pthread_create error\n");
            return EXIT_FAILURE;
        }
    }
    for (int i = 0; i < s; i++) {
        if (pthread_join(stages[i].stage_tid, NULL) != 0) {
            fprintf(stderr, "pthread_join error\n");
            return EXIT_FAILURE;
        }
    }
    // Niszczenie mutexow i zwalnianie tablic
    for (int i = 0; i < concert.discography->album_count; i++) {
        int song_count = concert.discography->albums[i].song_count;
        for (int j = 0; j < song_count; j++) {
            if (pthread_mutex_destroy(&concert.mutexes[i][j]) != 0) {
                fprintf(stderr, "pthread_mutex_destroy error\n");
                exit(EXIT_FAILURE);
            }
        }
        free(concert.mutexes[i]);
    }
    free(concert.mutexes);
    free(stages);
    free_discography(concert.discography);
    return EXIT_SUCCESS;
}
