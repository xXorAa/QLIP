/* Guest regression for the actual qdos-socket library ABI, not host sockets.
 * EXEC WIN1_QLIPSCKPROBE;'host port' after starting QLIPNET[_CP2200].
 * The controlled peer must echo bytes. Result is written to WIN1_SCK_RESULT.
 */
#include <qdos.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

static const char payload[]="QLIP-SCK-ROUNDTRIP";
static int result(const char *text,int rc) {
  chanid_t ch=io_open("WIN1_SCK_RESULT",2);
  if(ch>=0) {
    io_sstrg(ch,50,(void *)text,(unsigned)strlen(text));
    io_close(ch);
  }
  return rc;
}

int main(int argc,char **argv) {
  struct hostent *host;
  struct sockaddr_in peer;
  chanid_t channel;
  int fd,rc,n,tries;
  unsigned got=0;
  char reply[64]; /* Deliberately larger than the reply: recv must short-read. */
  long port;
  char *end;
  if(argc!=3)return result("FAIL usage: host port\n",1);
  port=strtol(argv[2],&end,10);
  if(*end || port<1 || port>65535)return result("FAIL port\n",2);

  /* Verify case-insensitive control opens, close and slot reuse. */
  channel=io_open("sCk_",0);
  if(channel<0)return result("FAIL SCK open\n",3);
  io_close(channel);
  host=gethostbyname(argv[1]);
  if(!host || host->h_addrtype!=AF_INET || host->h_length!=4 ||
     !host->h_addr_list || !host->h_addr_list[0])
    return result("FAIL gethostbyname\n",4);
  memset(&peer,0,sizeof peer);
  peer.sin_family=AF_INET;peer.sin_port=(unsigned short)port;
  memcpy(&peer.sin_addr,host->h_addr_list[0],4);
  /* socket() opens lowercase tcp_ in mode 0; connect() uses A2 sockaddr. */
  fd=socket(AF_INET,SOCK_STREAM,0);
  if(fd<0)return result("FAIL socket\n",5);
  if(connect(fd,(struct sockaddr *)&peer,sizeof peer)<0) {
    close(fd);return result("FAIL connect\n",6);
  }
  for(tries=0;tries<400;tries++) {
    rc=send(fd,payload,sizeof payload-1,0);
    if(rc==(int)sizeof payload-1)break;
    if(rc>0) {close(fd);return result("FAIL unexpected short send\n",7);}
    mt_susjb(-1,1,(char *)0);
  }
  if(tries==400) {close(fd);return result("FAIL send\n",8);}
  for(tries=0;tries<400 && got<sizeof payload-1;tries++) {
    n=recv(fd,reply+got,sizeof reply-got,0);
    if(n>0)got+=(unsigned)n;
    else mt_susjb(-1,1,(char *)0);
  }
  close(fd);
  if(got!=sizeof payload-1 || memcmp(reply,payload,sizeof payload-1))
    return result("FAIL recv\n",9);
  return result("PASS SCK socket-library roundtrip\n",0);
}
