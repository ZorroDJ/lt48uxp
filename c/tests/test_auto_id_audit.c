#include <labtool48/labtool48.h>
#include "../src/internal.h"
#include "../../NewDeviceLib/sources/eprom-auto-id/word_pinouts.h"
#ifdef __linux__
#include <sys/prctl.h>
#endif

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* No USB. Model address selection and reset boundaries, not analogue ID mode. */
typedef struct fixture {
    lt48_auto_id_eprom_recipe recipe;
    unsigned shifted, reads, resets, voltage_writes, id_high, invalid;
    unsigned fail_reset;
    uint16_t manufacturer, device;
    unsigned char request[512];
    const unsigned char *probe_raw;
    int probe_timeout;
    unsigned setup_reset;
} fixture;

static unsigned char reverse(unsigned char n) {
    unsigned char r=0;
    for(unsigned i=0;i<8;i++){r=(unsigned char)((r<<1)|(n&1));n>>=1;}
    return r;
}
static lt48_status write_packet(void *ctx,uint8_t ep,const unsigned char *p,
    size_t n,size_t *done) {
    fixture *f=ctx;assert(ep==2&&n==512);*done=n;
    if(p[0]==0x21)return LT48_OK;
    memcpy(f->request,p,n);
    if(p[0]==0x2c) {
        if(!memcmp(p+1,"\1\x49\1\xaa\1\x55",6)) {
            ++f->resets;f->id_high=1; /* Released address needs establishing. */
            if(f->fail_reset==f->resets)return LT48_TIMEOUT;
        }
        for(size_t i=1;i+1<n&&p[i];i+=2) {
            if(p[i]==2&&p[i+1]/4==f->recipe.id_select_pin)
                f->id_high=p[i+1]&1;
            if(p[i]==1&&p[i+1]==0x10)++f->voltage_writes;
        }
    }
    return LT48_OK;
}
static lt48_status read_packet(void *ctx,uint8_t ep,unsigned char *p,
    size_t n,size_t *done) {
    fixture *f=ctx;assert(ep==0x88&&n==512);memset(p,0,n);*done=n;
    if(f->request[0]==0x0e) {
        uint32_t mask=((UINT32_C(1)<<(f->recipe.package_pin_count/2))-1)<<f->shifted;
        p[0]=reverse((unsigned char)(mask>>16));p[1]=reverse((unsigned char)(mask>>8));p[2]=reverse((unsigned char)mask);
        p[3]=(unsigned char)mask;p[4]=(unsigned char)(mask>>8);p[5]=(unsigned char)(mask>>16);
        if(f->probe_timeout)return LT48_TIMEOUT;
        if(f->probe_raw)memcpy(p,f->probe_raw,12);
        f->id_high=0; /* The original resident47 ends with zero line states. */
    } else if(f->request[0]==9) {
        unsigned attempt=f->reads/2;
        assert(f->request[1]==f->recipe.data_pin_count);
        assert(!memcmp(f->request+2,f->recipe.data_capture_codes,f->recipe.data_pin_count));
        assert(f->id_high==(f->reads&1));
        assert(f->resets==attempt+f->setup_reset); /* No live-rail pattern changes. */
        uint16_t value=(f->reads&1)?(f->device?f->device:0xb800):(attempt+1<(1u<<f->recipe.address_pattern_pin_count)?f->invalid:(f->manufacturer?f->manufacturer:0xc2));
        ++f->reads;p[0]=1;
        for(unsigned b=0;b<f->recipe.data_pin_count;b++)p[b+2]=(value>>b)&1;
    } else p[0]=1;
    return LT48_OK;
}

int main(int argc,char **argv) {
#ifdef __linux__
    (void)prctl(PR_SET_DUMPABLE,0);
#endif

    assert(argc==2);unsigned cases=0;
    lt48_protocol_transport t={write_packet,read_packet,NULL,NULL,LT48_EXECUTION_AUTO_ID_OPERATION};
    for(size_t i=0;i<lt48_auto_id_eprom_recipe_count();i++)for(unsigned fault=0;fault<4;fault++) {
        fixture f={0};assert(lt48_auto_id_eprom_recipe_get(i,&f.recipe)==LT48_OK);
        f.invalid=fault==2?0xffff:fault==1?0xff:0;
        /* 8-bit reads cannot yield FFFF. */
        if(f.recipe.data_pin_count==8&&f.invalid==0xffff)f.invalid=0xff;
        f.shifted=fault==3;
        lt48_auto_id_eprom_execution_result result;
        lt48_status st=lt48_auto_id_eprom_execute(&t,&f,1,0,0,LT48_AUTO_ID_EPROM_HARDWARE_AUTHORIZATION,&result);
        if(f.shifted) {
            assert(st==LT48_SAFETY_REJECTED&&f.reads==0&&f.voltage_writes==0&&f.resets==1);
        } else {
            unsigned attempts=1u<<f.recipe.address_pattern_pin_count;
            assert(st==LT48_OK&&result.manufacturer_id==0xc2&&result.device_id==(f.recipe.data_pin_count==16?0xb800:0));
            assert(f.reads==2*attempts&&f.resets==attempts);
            assert(result.command_transfer_count==2+5*attempts);
        }
        ++cases;
    }
    /* A failed intermediate reset must stop before the next ID pair, while
       still trying the independent finalizer. */
    fixture f={0};lt48_auto_id_eprom_recipe_find(32,&f.recipe);f.fail_reset=1;
    lt48_auto_id_eprom_execution_result result;
    assert(lt48_auto_id_eprom_execute(&t,&f,1,0,0,LT48_AUTO_ID_EPROM_HARDWARE_AUTHORIZATION,&result)==LT48_TIMEOUT);
    assert(f.reads==2&&f.resets==2&&result.finalizer_status==LT48_OK);++cases;

    /* Every word bit, including Q0 and the high byte, must survive the USB09
       per-pin reply decoder. This does not claim that a real chip drove it. */
    for(unsigned bit=0;bit<16;bit++) {
        fixture word={0};lt48_auto_id_eprom_recipe_find(40,&word.recipe);
        word.manufacturer=(uint16_t)(1u<<bit);word.device=(uint16_t)(1u<<bit);
        assert(lt48_auto_id_eprom_execute(&t,&word,1,0,0,LT48_AUTO_ID_EPROM_HARDWARE_AUTHORIZATION,&result)==LT48_OK);
        assert(result.manufacturer_id==(1u<<bit)&&result.device_id==(1u<<bit));++cases;
    }

    /* Issue8 real CMD47 captures: missing Q12 must stop BEFORE all ID
       voltages and reads. The second six bytes are auxiliary evidence, not
       a second pin bank; preserve them verbatim. */
    const unsigned char captures[][12]={
        {0xf8,0xff,0xff,0xfb,0xff,0x1f,0xff,0xf8,0x03,0,0,0},
        {0,0,0,0,0,0,0,0,0,0,0,0},
        {0xf8,0xff,0xff,0xff,0xff,0x1f,0xff,0xfc,0x03,0,0,0}};
    for(unsigned sample=0;sample<3;sample++) {
        fixture scan={0};lt48_auto_id_eprom_recipe_find(42,&scan.recipe);
        scan.probe_raw=captures[sample];
        lt48_status st=lt48_auto_id_eprom_execute(&t,&scan,1,0,0,
            LT48_AUTO_ID_EPROM_HARDWARE_AUTHORIZATION,&result);
        assert(result.socket_probe_completed&&result.finalizer_attempted&&result.finalizer_status==LT48_OK);
        assert(!memcmp(result.socket.raw,captures[sample],12));
        if(sample<2) {
            assert(st==(sample?LT48_SOCKET_EMPTY:LT48_CONTACT_MISMATCH));
            assert(!scan.reads&&!scan.voltage_writes&&!result.signature_attempted&&!result.has_signature&&scan.resets==1);
            if(!sample)assert(result.socket.missing_contact_mask[1]==4u);
        } else assert(st==LT48_OK&&scan.reads>0&&result.has_signature);
        ++cases;
    }
    /* Both rows and every interior position, including gaps hidden by their
       union: infer the same package, then reject before applying rails. */
    for(unsigned side=0;side<2;side++)for(unsigned bit=1;bit<20;bit++) {
        unsigned char raw[12];memcpy(raw,captures[2],12);
        if(side)raw[3+bit/8]&=(unsigned char)~(1u<<(bit%8));
        else raw[2-bit/8]&=(unsigned char)~(1u<<(7-bit%8));
        fixture scan={0};lt48_auto_id_eprom_recipe_find(42,&scan.recipe);scan.probe_raw=raw;
        assert(lt48_auto_id_eprom_execute(&t,&scan,1,0,0,
            LT48_AUTO_ID_EPROM_HARDWARE_AUTHORIZATION,&result)==LT48_CONTACT_MISMATCH);
        assert(result.socket.package_pin_count==42&&result.socket.missing_contact_mask[side]==(1u<<bit));
        assert(!scan.reads&&!scan.voltage_writes&&result.finalizer_status==LT48_OK);++cases;
    }
    fixture timed={0};lt48_auto_id_eprom_recipe_find(42,&timed.recipe);timed.probe_timeout=1;
    assert(lt48_auto_id_eprom_execute(&t,&timed,1,0,0,
        LT48_AUTO_ID_EPROM_HARDWARE_AUTHORIZATION,&result)==LT48_TIMEOUT);
    assert(!result.socket_probe_completed&&!timed.reads&&!timed.voltage_writes&&result.finalizer_status==LT48_OK);++cases;
    /* Explicit fixture bypass is bound, not an unchecked bit in an armed
       preparation. Empty sockets remain rejected even with the override. */
    unsigned char *idle=NULL;size_t idle_size=0;
    assert(lt48_installation_idle_fpga(argv[1],&idle,&idle_size)==LT48_OK);
    lt48_auto_id_eprom_preparation prep;
    assert(lt48_auto_id_eprom_prepare_layout(1,2,1,0,0,LT48_AUTO_ID_LAYOUT_AUTO,&prep)==LT48_OK);
    prep.socket_contact_bypass=1;lt48_auto_id_eprom_layout layout;
    assert(lt48_auto_id_eprom_preparation_layout(&prep,&layout)==LT48_SAFETY_REJECTED);++cases;
    for(unsigned bypass=0;bypass<2;bypass++)for(unsigned empty=0;empty<2;empty++) {
        assert(lt48_auto_id_eprom_prepare_layout_with_contact_policy(1,2,1,0,0,
            LT48_AUTO_ID_LAYOUT_AUTO,(int)bypass,&prep)==LT48_OK);
        fixture scan={0};scan.recipe=lt48_id_word42;scan.setup_reset=1;scan.probe_raw=captures[empty];
        lt48_status st=lt48_auto_id_eprom_execute_resources_internal(&t,&scan,&prep,idle,idle_size,&result);
        assert(st==(empty?LT48_SOCKET_EMPTY:bypass?LT48_OK:LT48_CONTACT_MISMATCH));
        assert(result.socket_contact_bypassed==(int)bypass&&result.finalizer_status==LT48_OK);
        assert(result.signature_attempted==(int)(bypass&&!empty));++cases;
    }
    free(idle);

    lt48_installation *x=NULL;assert(lt48_installation_open(argv[1],&x)==LT48_OK);
    memset(&result,0,sizeof(result));result.finalizer_attempted=1;result.has_signature=1;
    result.signature_requested=1;result.signature_attempted=1;
    result.socket.first_half_position=1;result.socket.package_pin_count=42;
    result.manufacturer_id=0x20;result.device_id=0xb0;
    size_t count=99;
    assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,NULL,0,&count)==LT48_OK&&count==0);++cases;
    result.device_id=0xb1;
    assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,NULL,0,&count)==LT48_BUFFER_TOO_SMALL&&count);
    lt48_auto_id_candidate *c=calloc(count,sizeof(*c));assert(c);
    assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,c,count,&count)==LT48_OK);
    for(size_t i=0;i<count;i++)assert(c[i].pin_count_match&&c[i].resolved_pin_count==42&&c[i].catalogue.unknown3==0);
    free(c);++cases;
    /* M27C800 Table 4 drives the ID byte on both halves of the bus.
       Match the documented pair without modifying raw samples or allowing
       arbitrary truncation, cross-part matching, or cross-package collisions. */
    const uint16_t signatures[][2]={{0x2020,0xb2b2},{0x2020,0xb1b0},
        {0x2020,0xb1b1},{0x2020,0xb2b3},{0x2120,0xb2b2},
        {0x0020,0xb2b2},{0x2020,0x00b2}};
    for(size_t pair=0;pair<sizeof(signatures)/sizeof(signatures[0]);pair++) {
        result.manufacturer_id=signatures[pair][0];
        result.device_id=signatures[pair][1];
        lt48_status st=lt48_installation_rank_auto_id_eprom_execution(x,&result,NULL,0,&count);
        if(pair==0 || pair==2) {
            assert(st==LT48_BUFFER_TOO_SMALL&&count==1);
            lt48_auto_id_candidate candidate;
            assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,&candidate,1,&count)==LT48_OK);
            assert(candidate.catalogue.device_name_length==7);
            assert(!memcmp(candidate.catalogue.device_name,pair==0?"M27C800":"M27C160",7));
            assert(candidate.resolved_pin_count==42&&candidate.pin_count_match);
        } else assert(st==LT48_OK&&count==0);
        assert(result.manufacturer_id==signatures[pair][0]&&result.device_id==signatures[pair][1]);
        ++cases;
    }
    const uint16_t lower_pairs[][2]={{0x0020,0x00b1},{0x2020,0xb1b1},
        {0x2020,0x00b1},{0x0020,0xb1b1},{0x7f20,0xaab1},
        {0x2020,0xb1b0},{0x2121,0xb1b1}};
    for(size_t pair=0;pair<sizeof(lower_pairs)/sizeof(lower_pairs[0]);pair++) {
        result.manufacturer_id=lower_pairs[pair][0];result.device_id=lower_pairs[pair][1];
        lt48_status st=lt48_installation_rank_auto_id_eprom_execution(x,&result,NULL,0,&count);
        if(pair<5) {
            assert(st==LT48_BUFFER_TOO_SMALL&&count>0);
            lt48_auto_id_candidate *matches=calloc(count,sizeof(*matches));assert(matches);
            assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,matches,count,&count)==LT48_OK);
            unsigned found=0;
            for(size_t n=0;n<count;n++) {
                assert(matches[n].catalogue.manufacturer_id==0x20&&matches[n].catalogue.device_id==0xb1);
                assert(matches[n].resolved_pin_count==42&&matches[n].catalogue.unknown3==0);
                if(matches[n].catalogue.device_name_length==7&&!memcmp(matches[n].catalogue.device_name,"M27C160",7))found++;
                else assert(pair==0); /* Existing exact-ID aliases unchanged. */
            }
            assert(found==1);free(matches);
        } else assert(st==LT48_OK&&count==0);
        assert(result.manufacturer_id==lower_pairs[pair][0]&&result.device_id==lower_pairs[pair][1]);++cases;
    }
    result.manufacturer_id=0x2020;result.device_id=0xb1b1;
    result.socket.package_pin_count=40;
    assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,NULL,0,&count)==LT48_OK&&count==0);++cases;
    result.socket.package_pin_count=42;
    lt48_auto_id_observation lower_raw;
    assert(lt48_auto_id_eprom_execution_observation(&result,&lower_raw)==LT48_OK);
    assert(lt48_installation_rank_auto_id(x,&lower_raw,NULL,0,&count)==LT48_OK&&count==0);++cases;
    result.manufacturer_id=0x2020;result.device_id=0xb2b2;
    result.socket.package_pin_count=40;
    assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,NULL,0,&count)==LT48_OK&&count==0);++cases;
    result.socket.package_pin_count=42;
    lt48_auto_id_observation raw;
    assert(lt48_auto_id_eprom_execution_observation(&result,&raw)==LT48_OK);
    assert(lt48_installation_rank_auto_id(x,&raw,NULL,0,&count)==LT48_OK&&count==0);++cases;
    result.socket.first_half_position=2;
    assert(lt48_installation_rank_auto_id_eprom_execution(x,&result,NULL,0,&count)==LT48_SAFETY_REJECTED&&count==0);++cases;
    lt48_installation_close(x);
    printf("PASS %u EPROM identity cases: six recipes, retries/reset failure, shifted insertion, real catalogue collisions; no USB\n",cases);
    return 0;
}
