#pragma once

int omp_get_num_threads(void);
int omp_get_thread_num(void);
int omp_get_max_threads(void);
double omp_get_wtime(void);
void omp_set_num_threads(int);
