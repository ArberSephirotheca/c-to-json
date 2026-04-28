#pragma once

#define MPI_SUCCESS 0
#define MPI_COMM_WORLD ((MPI_Comm)0x44000000)
#define MPI_COMM_NULL  ((MPI_Comm)0x04000000)
#define MPI_DOUBLE     ((MPI_Datatype)0x4c00080b)
#define MPI_FLOAT      ((MPI_Datatype)0x4c00040a)
#define MPI_INT        ((MPI_Datatype)0x4c000405)
#define MPI_LONG       ((MPI_Datatype)0x4c000807)
#define MPI_LONG_LONG_INT ((MPI_Datatype)0x4c000809)
#define MPI_UNSIGNED      ((MPI_Datatype)0x4c000406)
#define MPI_UNSIGNED_LONG ((MPI_Datatype)0x4c000808)
#define MPI_UNSIGNED_LONG_LONG ((MPI_Datatype)0x4c000c0a)
#define MPI_CHAR       ((MPI_Datatype)0x4c00010d)
#define MPI_BYTE       ((MPI_Datatype)0x4c00010d)
#define MPI_SHORT      ((MPI_Datatype)0x4c000204)
#define MPI_SUM        ((MPI_Op)0x58000003)
#define MPI_MAX        ((MPI_Op)0x58000001)
#define MPI_MIN        ((MPI_Op)0x58000002)
#define MPI_PROD       ((MPI_Op)0x58000004)
#define MPI_LAND       ((MPI_Op)0x58000005)
#define MPI_LOR        ((MPI_Op)0x58000006)
#define MPI_BAND       ((MPI_Op)0x58000007)
#define MPI_BOR        ((MPI_Op)0x58000008)
#define MPI_STATUS_IGNORE   ((MPI_Status*)1)
#define MPI_STATUSES_IGNORE ((MPI_Status*)1)
#define MPI_REQUEST_NULL    ((MPI_Request)0x2c000000)
#define MPI_ANY_SOURCE -2
#define MPI_ANY_TAG    -1

typedef int MPI_Comm;
typedef int MPI_Datatype;
typedef int MPI_Op;
typedef int MPI_Request;
typedef int MPI_Group;
typedef int MPI_Errhandler;
typedef long long MPI_Aint;
typedef int MPI_Fint;

typedef struct MPI_Status {
  int MPI_SOURCE;
  int MPI_TAG;
  int MPI_ERROR;
  int count;
} MPI_Status;

int MPI_Init(int* argc, char*** argv);
int MPI_Finalize(void);
int MPI_Initialized(int* flag);
int MPI_Comm_size(MPI_Comm comm, int* size);
int MPI_Comm_rank(MPI_Comm comm, int* rank);
int MPI_Barrier(MPI_Comm comm);
int MPI_Bcast(void* buffer, int count, MPI_Datatype dt, int root, MPI_Comm comm);
int MPI_Allreduce(const void* sendbuf, void* recvbuf, int count,
                  MPI_Datatype dt, MPI_Op op, MPI_Comm comm);
int MPI_Reduce(const void* sendbuf, void* recvbuf, int count,
               MPI_Datatype dt, MPI_Op op, int root, MPI_Comm comm);
int MPI_Send(const void* buf, int count, MPI_Datatype dt,
             int dest, int tag, MPI_Comm comm);
int MPI_Recv(void* buf, int count, MPI_Datatype dt,
             int source, int tag, MPI_Comm comm, MPI_Status* status);
int MPI_Isend(const void* buf, int count, MPI_Datatype dt,
              int dest, int tag, MPI_Comm comm, MPI_Request* request);
int MPI_Irecv(void* buf, int count, MPI_Datatype dt,
              int source, int tag, MPI_Comm comm, MPI_Request* request);
int MPI_Wait(MPI_Request* request, MPI_Status* status);
int MPI_Waitall(int count, MPI_Request* req, MPI_Status* statuses);
int MPI_Sendrecv(const void* sendbuf, int sendcount, MPI_Datatype sendtype,
                 int dest, int sendtag,
                 void* recvbuf, int recvcount, MPI_Datatype recvtype,
                 int source, int recvtag,
                 MPI_Comm comm, MPI_Status* status);
int MPI_Allgather(const void* sendbuf, int sendcount, MPI_Datatype sendtype,
                  void* recvbuf, int recvcount, MPI_Datatype recvtype,
                  MPI_Comm comm);
int MPI_Gather(const void* sendbuf, int sendcount, MPI_Datatype sendtype,
               void* recvbuf, int recvcount, MPI_Datatype recvtype,
               int root, MPI_Comm comm);
int MPI_Scatter(const void* sendbuf, int sendcount, MPI_Datatype sendtype,
                void* recvbuf, int recvcount, MPI_Datatype recvtype,
                int root, MPI_Comm comm);
double MPI_Wtime(void);
double MPI_Wtick(void);
int MPI_Abort(MPI_Comm comm, int errorcode);
