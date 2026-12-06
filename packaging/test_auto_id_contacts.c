#undef NDEBUG
#include <labtool48/labtool48.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Independent socket fixtures: the left half is bit-reversed and byte-
 * reversed on the wire; the right half is little endian. */
static unsigned char reverse(unsigned char b) {
    unsigned char r=0;for(unsigned i=0;i<8;i++){r=(unsigned char)((r<<1)|(b&1));b>>=1;}return r;
}
static void capture(unsigned char *raw,uint32_t left,uint32_t right) {
    raw[0]=reverse((unsigned char)(left>>16));raw[1]=reverse((unsigned char)(left>>8));
    raw[2]=reverse((unsigned char)left);raw[3]=(unsigned char)right;
    raw[4]=(unsigned char)(right>>8);raw[5]=(unsigned char)(right>>16);
}
int main(void) {
    lt48_contact_check_profile p={0};lt48_contact_diagnosis d;unsigned char raw[12]={0};
    p.pin_count=48;p.required[0]=p.required[1]=0xffffff;
    capture(raw,0xffffff,0xffffff);
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_DEVICE_PRESENT&&d.source_code==4);
    capture(raw,0,0);
    assert(lt48_contact_check_diagnose(&p,raw,0,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_NO_DEVICE&&d.source_code==0);
    capture(raw,0x7fffff,0xffffff); /* ZIF1, leftmost bit of the left half */
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_POOR_CONTACT&&d.source_code==2&&d.missing_pin_count==1);
    assert(d.missing_package_pins[0]==1&&d.missing_zif_pins[0]==1);
    capture(raw,0xffffff,0xfffffe); /* right half starts with ZIF25 */
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_POOR_CONTACT&&d.missing_zif_pins[0]==25);
    capture(raw,0xfffc00,0xffffff);
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_POOR_CONTACT&&d.missing_pin_count==10);
    capture(raw,0xfff800,0xffffff);
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_INSERTION_ERROR&&d.missing_pin_count==11);
    p.auxiliary[0]=1;p.adapter[0]=2;capture(raw,3,0);
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_EMPTY_ADAPTER&&d.source_code==1);
    /* A second-phase sample may supply auxiliary contacts, not adapter
     * contacts; the fourth mask pair must remain independent. */
    capture(raw,0xfffffe,0xffffff);capture(raw+6,1,0);
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_DEVICE_PRESENT);
    memset(raw+6,0,6);p.alternate=1;
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_DEVICE_PRESENT);
    memset(&p,0,sizeof(p));memset(raw,0,sizeof(raw));p.pin_count=28;
    p.required[0]=p.required[1]=0x3fff;p.forbidden[0]=p.forbidden[1]=0xffc000;
    capture(raw,0x7ffe,0x7ffe);
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_SHIFTED&&d.inserted_slots==1&&d.measured_pin_count==28);
    capture(raw,0xffff,0xffff);
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_UNMATCHED&&d.measured_pin_count==32);
    capture(raw,0x1fff,0x3fff); /* package pin1 = ZIF11 in centered 28-pin map */
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_OK);
    assert(d.kind==LT48_CONTACT_POOR_CONTACT&&d.missing_package_pins[0]==1&&d.missing_zif_pins[0]==11);
    p.adapter[0]=0x1000000;
    assert(lt48_contact_check_diagnose(&p,raw,1,&d)==LT48_INVALID_ARGUMENT);
    puts("PASS original contact diagnosis: present, empty, adapter, auxiliary, placement, pin numbering, 10/11 threshold");
    return 0;
}
