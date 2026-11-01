/* Independent QDOS EXEC job. Does NOT link the stack or know the mailbox.
 * Exercises resident TCP_ or UDP_ over ordinary QDOS I/O calls.
 */
#include <qdos.h>
#include <string.h>
static const unsigned char tcp_message[]="QLIP-QLDOS-TCP-DEV";
static const unsigned char udp_message[]="QLIP-UDP-NATIVE";
static void result(const char *f,int rc) {
  chanid_t ch;
  char text[16];
  int k=0;
  const char *p="FAIL:";
  if(rc==0)p="PASS:";
  ch=io_open(f,2);
  if(ch<0)return;
  while(*p)text[k++]=*p++;
  if(rc>=10)text[k++]=(char)('0'+(rc/10)%10);
  text[k++]=(char)('0'+rc%10);text[k++]='\n';
  io_sstrg(ch,50,text,k);
  io_close(ch);
}
static int check(const char *name,const unsigned char *str,unsigned len) {
  chanid_t ch;
  unsigned n=0;
  unsigned long tries;
  char r;
  int ret=0, written;
  ch=io_open(name,1);
  if(ch<0)return 11;
  for(written=0;written<(int)len;written++) {
    unsigned long tries2;
    for(tries2=0;tries2<200;tries2++) {
      int e=io_sbyte(ch,0,(char)str[written]);
      if(e==0)break;
      if(e!=-1) {ret=12;goto done;}
      mt_susjb(-1,1,(char *)0);
    }
    if(tries2==200) {ret=12;goto done;}
  }
  for(tries=0;tries<400;tries++) {
    int err=io_fbyte(ch,5,&r);
    if(err==0) {
      if(r!=(char)str[n]) {ret=13;goto done;}
      if(++n==len)break;
    } else if(err!=-1 && err!=-10) {ret=14;goto done;}
    if(err==-10) {ret=15;goto done;}
    mt_susjb(-1,1,(char *)0);
  }
  if(n!=len)ret=16;
done:
  io_close(ch);
  return ret;
}
int main(void) {
  int rc=check("TCP_10.0.2.2:2323",tcp_message,sizeof tcp_message-1);
  result("WIN1_TCPOUT",rc);
  if(rc)return rc;
  rc=check("TCP_echo.test:2323",tcp_message,sizeof tcp_message-1);
  result("WIN1_DNSOUT",rc);
  if(rc)return rc;
  rc=check("UDP_10.0.2.2:5353",udp_message,sizeof udp_message-1);
  result("WIN1_UDPOUT",rc);
  return rc;
}
