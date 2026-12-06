/* Project-authored package smoke checks. No USB context is created. */
#undef NDEBUG
#include <labtool48/labtool48.h>
#include "../c/src/internal.h"
#include <assert.h>
#include <string.h>
static unsigned calls;
typedef struct {unsigned mask,calls,renewed;} led_endpoint;
static lt48_status led_bulk(void *ctx,uint8_t ep,unsigned char *data,size_t n,unsigned timeout,size_t *done) {
 led_endpoint *e=ctx;(void)timeout;++e->calls;*done=n;
 if(ep==2){
  if(n!=512)return LT48_PROTOCOL_ERROR;
  if(data[0]==0x21){
   if(memcmp(data,"\x21\x10\x0a\xf4\x01\0\0",7))return LT48_PROTOCOL_ERROR;
   e->renewed=1;return LT48_OK;
  }
  if(!e->renewed)return LT48_TIMEOUT;
  if(data[0]!=0x2c||data[1]!=1||data[2]!=0x40||data[3]!=1||data[4]!=e->mask)return LT48_PROTOCOL_ERROR;
  return LT48_OK;
 }
 if(ep!=0x88)return LT48_PROTOCOL_ERROR;
 memset(data,1,n);return LT48_OK;
}
static lt48_status no_write(void *c,uint8_t e,const unsigned char *d,size_t n,size_t *done){(void)c;(void)e;(void)d;(void)n;*done=0;++calls;return LT48_USB_ERROR;}
static lt48_status no_read(void *c,uint8_t e,unsigned char *d,size_t n,size_t *done){(void)c;(void)e;(void)d;(void)n;*done=0;++calls;return LT48_USB_ERROR;}
static int cancelled(void *c){(void)c;return 1;}
int main(void) {
 /* Each call starts with an expired bridge watchdog, as after Comm Test. */
 led_endpoint endpoint={0};lt48_programmer programmer={0};
 programmer.interface_claimed=programmer.transport_ready=1;
 programmer.backend_context=&endpoint;programmer.bulk=led_bulk;
 for(unsigned mask=0;mask<8;mask++){
  endpoint=(led_endpoint){.mask=mask};
  assert(lt48_programmer_set_indicators(&programmer,mask,2000)==LT48_OK);
  assert(endpoint.renewed&&endpoint.calls==3&&!programmer.execution_active);
 }
 /* Auto-ID requires a modern digest-bound plan and verified BYO idle. */
 for(unsigned layout=0;layout<=LT48_AUTO_ID_LAYOUT_ROM40;layout++) {
  lt48_auto_id_eprom_preparation prep;lt48_auto_id_eprom_layout decoded;
  assert(lt48_auto_id_eprom_prepare_layout(7,6,1,0,0,(lt48_auto_id_eprom_layout)layout,&prep)==LT48_OK);
  assert(lt48_auto_id_eprom_preparation_layout(&prep,&decoded)==LT48_OK);
  assert((unsigned)decoded==layout);
  prep.confirmation_sha256[0]^=1;
  assert(lt48_auto_id_eprom_preparation_layout(&prep,&decoded)==LT48_SAFETY_REJECTED);
 }
 lt48_auto_id_eprom_preparation prep;
 lt48_auto_id_observation flash_identity;lt48_xp_flash_result flash_result;
 assert(lt48_xp_flash_validate_identity(NULL)==LT48_INVALID_ARGUMENT);
 unsigned no_flash_io=endpoint.calls;
 assert(lt48_programmer_read_xp_flash_identity(&programmer,NULL,2000,
     &flash_identity,&flash_result)==LT48_INVALID_ARGUMENT);
 assert(endpoint.calls==no_flash_io);
 lt48_auto_id_eprom_execution_result identity;
 assert(lt48_auto_id_eprom_prepare_layout(7,6,1,0,0,LT48_AUTO_ID_LAYOUT_AUTO,&prep)==LT48_OK);
 unsigned before=endpoint.calls;
 assert(lt48_programmer_execute_auto_id_eprom_with_resources(&programmer,&prep,NULL,0,2000,&identity)==LT48_SAFETY_REJECTED);
 assert(endpoint.calls==before);
 lt48_protocol_transport api={no_write,no_read,cancelled,NULL,0};
 lt48_hardware_test_result hw;
 assert(lt48_hardware_test_execute(LT48_HARDWARE_TEST_ECHO,NULL,0,&api,NULL,&hw)==LT48_CANCELLED);
 assert(lt48_hardware_test_execute(LT48_HARDWARE_TEST_EMPTY_SOCKET,NULL,0,&api,NULL,&hw)==LT48_SAFETY_REJECTED);
 lt48_contact_check_profile contact={0};lt48_contact_check_result contacts;
 assert(lt48_contact_check_execute(&contact,&api,NULL,&contacts)==LT48_SAFETY_REJECTED);
 assert(!calls);
 lt48_diagnostics_report report;
 assert(lt48_diagnostics_self_test(NULL, &report)==LT48_OK);
 assert(report.passed);
 lt48_buffer *buffer=NULL;
 unsigned char bytes[2]={0x12,0xed},readback[2]={0};
 const size_t capacity=8u*1024u*1024u+512u;
 assert(lt48_buffer_create(capacity,0xff,&buffer)==LT48_OK);
 assert(lt48_buffer_size(buffer)==capacity);
 assert(lt48_buffer_write(buffer,capacity-2,bytes,2)==LT48_OK);
 assert(lt48_buffer_read(buffer,capacity-2,readback,2)==LT48_OK);
 assert(memcmp(bytes,readback,2)==0);
 assert(lt48_buffer_write(buffer,capacity-1,bytes,2)!=LT48_OK);
 lt48_buffer_close(buffer);
 buffer=NULL;
 assert(lt48_buffer_create_sparse(512,&buffer)==LT48_OK);
 int known=1;
 assert(lt48_buffer_range_known(buffer,0,512,&known)==LT48_OK && !known);
 assert(lt48_buffer_write_acquired(buffer,0,bytes,2)==LT48_OK);
 assert(lt48_buffer_known_size(buffer)==2);
 lt48_buffer_close(buffer);
 return 0;
}
