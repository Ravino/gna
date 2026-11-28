#include <stdio.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <string.h>
#include <errno.h>
#include <drm/gna_drm.h>
int main(int argc,char**argv){
  int fd=open(argv[1],O_RDWR); if(fd<0){perror("open");return 1;}
  unsigned long ids[]={GNA_PARAM_RECOVERY_TIMEOUT,GNA_PARAM_DEVICE_TYPE,GNA_PARAM_INPUT_BUFFER_S,GNA_PARAM_DDI_VERSION};
  const char*n[]={"recovery_timeout_s","device_type","input_buffer_size","ddi_version"};
  for(int i=0;i<4;i++){ union gna_parameter p; memset(&p,0,sizeof p); p.in.id=ids[i];
    int r=ioctl(fd,DRM_IOCTL_GNA_GET_PARAMETER,&p);
    if(r) printf("%s: ioctl err %s\n",n[i],strerror(errno)); else printf("%s = %llu (0x%llx)\n",n[i],(unsigned long long)p.out.value,(unsigned long long)p.out.value);}
  return 0;}
