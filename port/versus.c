// Mario hosts, Luigi joins. Discovery is LAN broadcast only. Once connected,
// exchange one numbered controller sample per frame over ordered TCP.
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <poll.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include "versus.h"
enum { PORT=37219, MAGIC=0x4e580117, DELAY=3 };
static int listener=-1, discovery=-1, peer=-1;
static unsigned tick,searching;
static uint32_t history[DELAY];
static void drop(int *fd){
    if(*fd>=0)close(*fd);
    *fd=-1;
}
void versus_close(void){
    drop(&listener);
    drop(&discovery);
    drop(&peer);
    tick=searching=0;
    memset(history,0,sizeof history);
}
static int ready(int fd,short events,int timeout){
    struct pollfd p={fd,events,0};
    return poll(&p,1,timeout)>0 && (p.revents&events);
}
static int transfer(void *data,int n,int write_mode){
    char *p=data;
    while(n){
        int k=write_mode?send(peer,p,n,0):recv(peer,p,n,0);
        if(k<0 && errno==EINTR)continue;
        if(k<=0)return 0;
        p+=k;
        n-=k;
    }
    return 1;
}
int versus_search(int join){
    int one=1;
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_port=htons(PORT)};
    if(discovery<0){
        discovery=socket(AF_INET,SOCK_DGRAM,0);
        if(discovery<0)return -1;
        if(join){
            if(bind(discovery,(struct sockaddr*)&addr,sizeof addr)<0)return -1;
        }else{
            listener=socket(AF_INET,SOCK_STREAM,0);
            if(listener<0)return -1;
            setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
            if(setsockopt(discovery,SOL_SOCKET,SO_BROADCAST,&one,sizeof one)<0 ||
               bind(listener,(struct sockaddr*)&addr,sizeof addr)<0 || listen(listener,1)<0)return -1;
        }
    }
    uint32_t hello=htonl(MAGIC);
    if(!join){
        if(searching++%20==0){
            addr.sin_addr.s_addr=INADDR_BROADCAST;
            if(sendto(discovery,&hello,sizeof hello,0,(struct sockaddr*)&addr,sizeof addr)<0)return -1;
        }
        if(!ready(listener,POLLIN,0))return 0;
        peer=accept(listener,NULL,NULL);
    }else{
        if(!ready(discovery,POLLIN,0))return 0;
        socklen_t len=sizeof addr;
        uint32_t beacon;
        if(recvfrom(discovery,&beacon,sizeof beacon,0,(struct sockaddr*)&addr,&len)!=sizeof beacon ||
           beacon!=hello)return 0;
        addr.sin_port=htons(PORT);
        peer=socket(AF_INET,SOCK_STREAM,0);
        if(peer<0)return -1;
        struct timeval wait={2,0};
        setsockopt(peer,SOL_SOCKET,SO_SNDTIMEO,&wait,sizeof wait);
        if(connect(peer,(struct sockaddr*)&addr,sizeof addr)<0){drop(&peer);return 0;}
    }
    if(peer<0)return -1;
    struct timeval limit={4,0};
    setsockopt(peer,SOL_SOCKET,SO_RCVTIMEO,&limit,sizeof limit);
    setsockopt(peer,SOL_SOCKET,SO_SNDTIMEO,&limit,sizeof limit);
    setsockopt(peer,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);
    uint32_t reply;
    if(!transfer(&hello,sizeof hello,1)||!transfer(&reply,sizeof reply,0)||reply!=hello)return -1;
    drop(&listener);
    drop(&discovery);
    return 1;
}
int versus_frame(int join,uint32_t *keys){
    uint32_t local=*keys&4095,packet[2]={htonl(tick),htonl(local)};
    if(!transfer(packet,sizeof packet,1))return 0;
    unsigned i=tick%DELAY;
    uint32_t own=history[i],other=0;
    history[i]=local;
    if(tick>=DELAY){
        if(!transfer(packet,sizeof packet,0)||ntohl(packet[0])!=tick-DELAY)return 0;
        other=ntohl(packet[1]);
        if(other>4095)return 0;
    }
    *keys=join?other|(own<<20):own|(other<<20);
    tick++;
    return 1;
}
