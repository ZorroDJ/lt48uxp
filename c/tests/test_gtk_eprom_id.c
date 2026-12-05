#include <gtk/gtk.h>
#include <labtool48/labtool48.h>
#include "../src/internal.h"
#ifdef __linux__
#include <sys/prctl.h>
#endif
static unsigned opens,executes,missing_idle;
static unsigned expected_layout, mirrored, socket_fault, expected_bypass;
static lt48_status idle_loader(const char *p,unsigned char **d,size_t *s){if(missing_idle)return LT48_NOT_FOUND;return lt48_installation_idle_fpga(p,d,s);}
static lt48_status fake_create(lt48_context **p){++opens;*p=(lt48_context*)1;return LT48_OK;}
static void fake_destroy(lt48_context *p){(void)p;}
static lt48_status fake_open(lt48_context *c,uint8_t b,uint8_t a,lt48_programmer **p){(void)c;(void)b;(void)a;*p=(lt48_programmer*)1;return LT48_OK;}
static void fake_close(lt48_programmer *p){(void)p;}
static lt48_status fake_init(lt48_programmer *p,unsigned t,lt48_transport_info *i){(void)p;(void)t;memset(i,0,sizeof(*i));return LT48_OK;}
static lt48_status fake_arm(lt48_programmer *p,const lt48_auto_id_eprom_preparation *r,uint32_t a){(void)p;g_assert_cmpuint(a,==,LT48_AUTO_ID_EPROM_HARDWARE_AUTHORIZATION);lt48_auto_id_eprom_layout layout;g_assert_cmpint(lt48_auto_id_eprom_preparation_layout(r,&layout),==,LT48_OK);g_assert_cmpuint(layout,==,expected_layout);return LT48_OK;}
static lt48_status fake_execute(lt48_programmer *p,const lt48_auto_id_eprom_preparation *r,const unsigned char *idle,size_t size,unsigned t,lt48_auto_id_eprom_execution_result *o){
 (void)p;(void)t;g_assert_true(lt48_auto_id_idle_valid_internal(idle,size));lt48_auto_id_eprom_layout layout;g_assert_cmpint(lt48_auto_id_eprom_preparation_layout(r,&layout),==,LT48_OK);g_assert_cmpuint(layout,==,expected_layout);g_assert_cmpint(r->socket_contact_bypass,==,expected_bypass);++executes;
 memset(o,0,sizeof(*o));o->signature_requested=o->signature_attempted=o->has_signature=o->finalizer_attempted=1;o->socket.first_half_position=1;
 o->socket.package_pin_count=expected_layout?40:42;o->manufacturer_id=expected_layout?0xc2:0x20;o->device_id=expected_layout==1?0x151:expected_layout==2?0xb800:0xb1;
 if(socket_fault){
  memset(o,0,sizeof(*o));o->socket_probe_completed=o->finalizer_attempted=1;
  o->operation_status=socket_fault==1?LT48_SOCKET_EMPTY:LT48_CONTACT_MISMATCH;
  if(socket_fault==2){o->socket.package_pin_count=42;o->socket.missing_contact_mask[1]=4;}
  return o->operation_status;
 }
 o->socket_contact_bypassed=expected_bypass;
 if(mirrored){o->manufacturer_id=0x2020;o->device_id=mirrored==1?0xb2b2:mirrored==2?0xb1b1:0x00b1;}
 return LT48_OK;
}
#define lt48_installation_idle_fpga idle_loader
#define lt48_context_create fake_create
#define lt48_context_destroy fake_destroy
#define lt48_programmer_open fake_open
#define lt48_programmer_close fake_close
#define lt48_programmer_transport_initialize fake_init
#define lt48_programmer_arm_auto_id_eprom fake_arm
#define lt48_programmer_execute_auto_id_eprom_with_resources fake_execute
#define main operator_main
#include "../apps/gtk/main.c"
#undef main
int main(int argc,char **argv){
#ifdef __linux__
 (void)prctl(PR_SET_DUMPABLE,0);
#endif
 g_assert_cmpint(argc,==,2);gtk_init();
 for(unsigned mode=0;mode<10;mode++){
  socket_fault=mode>=7&&mode<=8?mode-6:0;expected_bypass=mode==9;
  mirrored=mode>=4&&mode<=6?mode-3:0;missing_idle=mode==3;expected_layout=mode>=3?0:mode;opens=executes=0;
  eprom_auto_id_task request={0};request.installation_path=argv[1];request.layout=(lt48_auto_id_eprom_layout)expected_layout;request.timeout_ms=2000;request.socket_contact_bypass=expected_bypass;
  GTask *task=g_task_new(NULL,NULL,NULL,NULL);eprom_auto_id_worker(task,NULL,&request,NULL);
  eprom_auto_id_result *r=g_task_propagate_pointer(task,NULL);g_assert_nonnull(r);
  if(socket_fault){
   g_assert_cmpint(r->status,==,socket_fault==1?LT48_SOCKET_EMPTY:LT48_CONTACT_MISMATCH);
   g_assert_cmpuint(r->candidate_count,==,0);
   app_widgets view={0};view.auto_id_button=gtk_button_new();view.device_status=gtk_label_new("");
   view.auto_id_status=gtk_label_new("");view.read_preparation=gtk_label_new("");
   GTask *finished=g_task_new(NULL,NULL,NULL,NULL);
   g_task_return_pointer(finished,r,eprom_auto_id_result_free);
   eprom_auto_id_finished(NULL,G_ASYNC_RESULT(finished),&view);
   g_object_unref(finished);
   const char *text=gtk_label_get_text(GTK_LABEL(view.auto_id_status));
   g_assert_null(strstr(text,"programmer not found"));
   g_assert_nonnull(strstr(text,socket_fault==1?"socket empty":"missing contact at ZIF pin 27"));
   g_assert_nonnull(strstr(text,"No signature voltage applied"));
   g_object_unref(task);continue;
  }
  if(missing_idle){g_assert_cmpint(r->status,==,LT48_NOT_FOUND);g_assert_cmpuint(opens,==,0);g_assert_cmpuint(executes,==,0);}
  else{g_assert_cmpint(r->status,==,LT48_OK);g_assert_cmpuint(opens,==,1);g_assert_cmpuint(executes,==,1);g_assert_cmpuint(r->candidate_count,>,0);}
  if(mirrored){g_assert_cmpuint(r->candidate_count,==,1);g_assert_cmpuint(r->execution.manufacturer_id,==,0x2020);g_assert_cmpuint(r->execution.device_id,==,mirrored==1?0xb2b2:mirrored==2?0xb1b1:0x00b1);g_assert_cmpuint(r->candidates[0].catalogue.device_name_length,==,7);g_assert_true(!memcmp(r->candidates[0].catalogue.device_name,mirrored==1?"M27C800":"M27C160",7));}
  eprom_auto_id_result_free(r);g_object_unref(task);
 }
 eprom_auto_id_result error={0};error.status=LT48_NOT_FOUND;
 char *msg=eprom_auto_id_failure_message(&error);g_assert_nonnull(strstr(msg,"programmer not found"));g_free(msg);
 error.status=LT48_CLEANUP_FAILED;error.execution.socket_probe_completed=1;error.execution.operation_status=LT48_SOCKET_EMPTY;
 msg=eprom_auto_id_failure_message(&error);g_assert_nonnull(strstr(msg,"socket cleanup failed"));g_assert_null(strstr(msg,"No signature voltage applied"));g_free(msg);
 app_widgets w={0};w.auto_id_vendor_list=gtk_list_box_new();w.auto_id_list=gtk_list_box_new();w.auto_id_accept_button=gtk_button_new();
 w.auto_id_candidate_evidence=g_array_new(FALSE,FALSE,sizeof(auto_id_candidate_evidence));auto_id_candidate_evidence e={0};g_array_append_val(w.auto_id_candidate_evidence,e);
 gtk_list_box_append(GTK_LIST_BOX(w.auto_id_list),gtk_label_new("old candidate"));
 auto_id_layout_changed(NULL,NULL,&w);g_assert_cmpuint(w.auto_id_candidate_evidence->len,==,0);g_assert_null(gtk_widget_get_first_child(w.auto_id_list));g_assert_false(gtk_widget_get_sensitive(w.auto_id_accept_button));
 g_array_unref(w.auto_id_candidate_evidence);puts("PASS ten actual GUI workers, empty/contact UI reporting, fixture bypass and layout invalidation; mandatory BYO before USB; no hardware");return 0;
}
