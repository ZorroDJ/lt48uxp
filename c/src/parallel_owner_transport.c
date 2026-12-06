#include "parallel_owner_transport.h"
#include "parallel_byte_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Translate FX2 packet forms to the identified monitor/port byte stream. ACKs and
 * pin caches belong to the FX2 and are emulated locally; source plans remain
 * responsible for chip-specific pin maps, applets and cleanup. */
enum read_cycle { COMMAND_THEN_READ, DATA_THEN_READ, READ_THEN_DATA };

struct lt48_parallel_owner_transport {
    lt48_parallel_port *port;
    unsigned timeout_ms;
    uint16_t packet_size;
    uint8_t signature[2], pins[6], command_byte;
    uint8_t reply[512];
    size_t reply_size, bulk_remaining, stage_remaining;
    enum read_cycle bulk_cycle;
    int upgrade_packet_size, byte_mode, checked_stage, stage_failed;
    size_t stage_total, stage_done;
    unsigned stage_full_blocks, stage_tail, stage_width;
    unsigned packets, sent, received, read_blocks;
};

static unsigned word(const unsigned char *p) {
    return p[0] | ((unsigned)p[1] << 8);
}

static lt48_status send_byte(lt48_parallel_owner_transport *s, uint8_t byte) {
    lt48_status status=s->byte_mode ?
        lt48_parallel_byte_send_command_internal(s->port,byte,s->timeout_ms) :
        lt48_parallel_monitor_send_internal(s->port,byte,s->timeout_ms);
    ++s->sent;
    if(status!=LT48_OK && getenv("LT48_PARALLEL_OWNER_TRACE"))
        fprintf(stderr,"LTKP1 send failed byte#%u value=%02x status=%s\n",
            s->sent,byte,lt48_status_string(status));
    return status;
}

static lt48_status send_payload(lt48_parallel_owner_transport *s, uint8_t byte) {
    lt48_status status=s->byte_mode ?
        lt48_parallel_byte_send_data_internal(s->port,byte,s->timeout_ms) :
        lt48_parallel_monitor_payload_internal(s->port,byte,s->timeout_ms);
    ++s->sent;
    if(status!=LT48_OK && getenv("LT48_PARALLEL_OWNER_TRACE"))
        fprintf(stderr,"LTKP1 payload failed byte#%u value=%02x status=%s\n",
            s->sent,byte,lt48_status_string(status));
    return status;
}

static lt48_status receive_byte(lt48_parallel_owner_transport *s, uint8_t *out) {
    lt48_status status=s->byte_mode ?
        lt48_parallel_byte_receive_internal(s->port,out,s->timeout_ms) :
        lt48_parallel_monitor_sample_internal(s->port,out,s->timeout_ms);
    ++s->received;
    if(status!=LT48_OK && getenv("LT48_PARALLEL_OWNER_TRACE"))
        fprintf(stderr,"LTKP1 receive failed byte#%u status=%s\n",
            s->received,lt48_status_string(status));
    return status;
}

static void ack(lt48_parallel_owner_transport *s) {
    memset(s->reply,0,s->packet_size);
    s->reply[0]=1u;
    s->reply_size=s->packet_size;
}

static lt48_status send_bytes(lt48_parallel_owner_transport *s,
                              const unsigned char *data,size_t count) {
    lt48_status status=LT48_OK;
    for(size_t i=0;i<count && status==LT48_OK;i++)
        status=send_byte(s,data[i]);
    return status;
}

/* Original FX2 helpers: 02D9 is the command/address strobe, 031E is the
 * data strobe, 02AC samples the data bus. A sample must not hide a grant. */
static lt48_status read_cycle(lt48_parallel_owner_transport *s,
    enum read_cycle cycle,uint8_t value,uint8_t *out) {
    lt48_status status=LT48_OK;
    if(cycle==COMMAND_THEN_READ)status=send_byte(s,value);
    else if(cycle==DATA_THEN_READ)status=send_payload(s,value);
    if(status==LT48_OK)status=receive_byte(s,out);
    if(status==LT48_OK && cycle==READ_THEN_DATA)status=send_payload(s,value);
    return status;
}

/* Preserve the original 47 remaining-counter diagnostics at FC02..FC08.
 * The original reports its loop registers, not a linear mismatch address. */
static void checked_stage_failure(lt48_parallel_owner_transport *s) {
    size_t full_size=(size_t)s->stage_full_blocks*s->packet_size;
    size_t index=s->stage_done;
    unsigned size,index_in_chunk,base;
    if(index<full_size){
        unsigned remaining=s->stage_full_blocks-(unsigned)(index/s->packet_size);
        s->reply[2]=(uint8_t)remaining;s->reply[3]=(uint8_t)(remaining>>8);
        if(s->stage_tail){
            /* After a full-packet failure, native 47 drains the tail without
             * driving it and records its untouched loop counters as well. */
            unsigned tail_high=(s->stage_tail>>8)+((s->stage_tail&255u)!=0u);
            s->reply[6]=(uint8_t)s->stage_tail;
            s->reply[7]=(uint8_t)(tail_high-1u+(tail_high==0u));
        }
        size=s->packet_size;index_in_chunk=(unsigned)(index%s->packet_size);base=4u;
    }else{
        size=s->stage_tail;index_in_chunk=(unsigned)(index-full_size);base=6u;
    }
    unsigned initial_low=size&255u;
    unsigned zeroes=initial_low ?
        (index_in_chunk<initial_low?0u:1u+(index_in_chunk-initial_low)/256u) :
        index_in_chunk/256u;
    unsigned high=(size>>8)+(initial_low!=0u)-zeroes;
    unsigned low=(size-index_in_chunk-1u)&255u;
    s->reply[base]=(uint8_t)low;
    s->reply[base+1u]=(uint8_t)(high-1u+(base==4u?(low==0u):(high==0u)));
    s->stage_failed=1;
}

static lt48_status transport_write_impl(void *context,uint8_t endpoint,
    const unsigned char *data,size_t size,size_t *out_transferred) {
    lt48_parallel_owner_transport *s=context;
    lt48_status status=LT48_OK;
    if(s==NULL || data==NULL || out_transferred==NULL || size==0u)
        return LT48_INVALID_ARGUMENT;
    *out_transferred=0u;
    if(endpoint==4u){
        if(size>s->stage_remaining) return LT48_PROTOCOL_ERROR;
        for(size_t i=0;i<size && status==LT48_OK;i++){
            if(!s->checked_stage)status=send_payload(s,data[i]);
            else if(!s->stage_failed){
                uint8_t result=0;
                status=read_cycle(s,DATA_THEN_READ,data[i],&result);
                if(status==LT48_OK && !(result&1u))checked_stage_failure(s);
            }
            if(status==LT48_OK)++s->stage_done;
        }
        if(status==LT48_OK){
            s->stage_remaining-=size;*out_transferred=size;
            if(!s->stage_remaining && s->checked_stage){
                s->reply[0]=s->stage_failed?0u:1u;
                s->reply[1]=0u;s->reply[8]=0u;
                s->reply_size=s->packet_size;
            }
        }
        return status;
    }
    if(endpoint!=2u || s->stage_remaining || s->bulk_remaining || s->reply_size)
        return LT48_PROTOCOL_ERROR;
    ++s->packets;
    if(getenv("LT48_PARALLEL_OWNER_TRACE")){
        fprintf(stderr,"FX2 packet#%u op=%02x first=",s->packets,data[0]);
        for(size_t i=0;i<12u && i<size;i++)fprintf(stderr,"%02x",data[i]);
        fputc('\n',stderr);
    }
    switch(data[0]) {
    case 0x00: case 0x01:
        if(size<2u)return LT48_FORMAT_ERROR;
        status=data[0]==0u?send_byte(s,data[1]):send_payload(s,data[1]);
        if(status==LT48_OK)ack(s);
        break;
    case 0x02: case 0x04:
        if(size<2u)return LT48_FORMAT_ERROR;
        ack(s);
        status=data[0]==0x04u ?
            read_cycle(s,DATA_THEN_READ,data[1],s->reply+2) :
            receive_byte(s,s->reply+2);
        break;
    case 0x05: case 0x0f:
        if(size<3u || word(data+1)>size-3u)return LT48_FORMAT_ERROR;
        /* Native 05 uses helper031E (data); 0F uses02D9 (address).
         * The counted headers are equal, the electrical strobes are not. */
        if(data[0]==0x0fu)status=send_bytes(s,data+3,word(data+1));
        else for(size_t i=0;i<word(data+1) && status==LT48_OK;i++)
            status=send_payload(s,data[3u+i]);
        if(status==LT48_OK)ack(s);
        break;
    case 0x06: case 0x0e: case 0x42:
        if(size<3u || !word(data+1) || word(data+1)>s->packet_size)
            return LT48_FORMAT_ERROR;
        memset(s->reply,0,s->packet_size);
        for(size_t i=0;i<word(data+1) && status==LT48_OK;i++)
            status=read_cycle(s,data[0]==0x06u?DATA_THEN_READ:
                data[0]==0x0eu?COMMAND_THEN_READ:READ_THEN_DATA,
                s->command_byte,s->reply+i);
        if(status==LT48_OK)s->reply_size=s->packet_size;
        break;
    case 0x09:
        /* Native0691: select input (code|2), sample data bit0, repeat.
         * Auto Select EPROM uses this for the manufacturer/device signature. */
        if(size<2u || !data[1] || data[1]>size-2u ||
           data[1]>s->packet_size-2u)return LT48_FORMAT_ERROR;
        ack(s);
        for(size_t i=0;i<data[1] && status==LT48_OK;i++){
            uint8_t value=0;
            status=read_cycle(s,DATA_THEN_READ,(uint8_t)(data[i+2u]|2u),&value);
            if(status==LT48_OK)s->reply[i+2u]=(uint8_t)(value&1u);
        }
        break;
    case 0x0d: {
        uint8_t value=0;
        if(size<2u || data[1]>1u)return LT48_FORMAT_ERROR;
        status=receive_byte(s,&value);
        if(status==LT48_OK){
            ack(s);
            s->reply[2]=data[1] ? (uint8_t)((value>>1)|(value<<7)) :
                                  (uint8_t)((value<<3)|(value>>5));
        }
        break;
    }
    case 0x03:
        status=lt48_parallel_owner_wait_ready_internal(s->port,s->byte_mode,
                                                       s->timeout_ms);
        if(status!=LT48_OK)break;
        ack(s);
        break;
    case 0x11:
        if(size<6u || data[1]!=0xaau || data[2]!=0x55u)return LT48_FORMAT_ERROR;
        if(data[3]==0u){
            unsigned requested=word(data+4);
            if(requested!=64u && requested!=512u)return LT48_UNSUPPORTED;
            s->packet_size=(uint16_t)requested;
        }else if(data[3]==2u){
            ack(s);s->reply[2]=(uint8_t)s->packet_size;
            s->reply[3]=(uint8_t)(s->packet_size>>8);
            break;
        }else if(data[3]==1u){
            ack(s);
            s->reply[2]=0x80u; /* source 512-byte plans require high-speed */
            s->upgrade_packet_size=s->packet_size==64u;
            break;
        }else return LT48_UNSUPPORTED;
        ack(s);
        break;
    case 0x20:
        if(size<3u)return LT48_FORMAT_ERROR;
        memcpy(s->signature,data+1,2u);
        break;
    case 0x21:
        if(size<5u)return LT48_FORMAT_ERROR;
        break;
    case 0x29:
        if(size<5u || data[1]!=0xaau || data[2]!=0x55u)
            return LT48_FORMAT_ERROR;
        ack(s);
        break;
    case 0x2a:
        if(size<5u || data[1]!=0xaau || data[2]!=0x55u)
            return LT48_FORMAT_ERROR;
        if(data[3]<sizeof(s->pins))s->pins[data[3]]=data[4];
        else if(data[3]!=0x80u && data[3]!=0x81u)return LT48_UNSUPPORTED;
        ack(s);
        if(data[3]>=0x80u)s->reply[2]=s->pins[data[3]-0x80u];
        break;
    case 0x2c:
        for(size_t i=1u;i<size;){
            uint8_t op=data[i++];
            if(op==0u)break;
            if(i==size)return LT48_FORMAT_ERROR;
            uint8_t value=data[i++];
            if(op==1u)status=send_byte(s,value);
            else if(op==2u)status=send_payload(s,value);
            else if(op==3u){
                if(!s->reply_size)ack(s);
                status=receive_byte(s,s->reply+2);
            }else if(op==4u || op==8u){
                /* FX2 timeout rearm, not a write to the pin-cache shadows. */
            }
            else return LT48_UNSUPPORTED;
            if(status!=LT48_OK)return status;
        }
        /* ROM 4.10 initializes XRAM 4850 to 0290 at reset and on command
         * 6D. ROM 2.20 has the same active 0F handler but command 6D is
         * RET; its command table begins at 026B. The 14.40 applets read
         * this pointer at run time. */
        if(!s->byte_mode && size>=6u && data[1]==1u && data[2]==0x0fu &&
           data[3]==1u && data[4]==7u && data[5]==0u){
            const unsigned char table[]={0x6bu,0x02u};
            status=lt48_parallel_monitor_ram_write(s->port,0x4850u,
                table,sizeof(table),s->timeout_ms);
            if(status!=LT48_OK)return status;
            if(getenv("LT48_PARALLEL_OWNER_TRACE"))
                fprintf(stderr,"ROM220 table pointer XRAM 4850 = 026B\n");
        }
        if(!s->reply_size)ack(s);
        break;
    case 0x40:
        /* FX2 opcode 40 is command/address-write then read, not command 40 (LED).
         * Resident LED commands arrive inside controller-write packets. */
        if(size<2u)return LT48_FORMAT_ERROR;
        ack(s);status=read_cycle(s,COMMAND_THEN_READ,data[1],s->reply+2);
        break;
    case 0x41:
        if(size<2u)return LT48_FORMAT_ERROR;
        ack(s);status=read_cycle(s,READ_THEN_DATA,data[1],s->reply+2);
        break;
    case 0x43: case 0x46:
        if(size<6u)return LT48_FORMAT_ERROR;
        s->command_byte=data[5];
        s->bulk_cycle=data[0]==0x46u?READ_THEN_DATA:DATA_THEN_READ;
        s->bulk_remaining=(size_t)word(data+1)*s->packet_size+word(data+3);
        if(s->bulk_remaining==0u)
            return LT48_SAFETY_REJECTED;
        break;
    case 0x44: case 0x47:
        if(size<(data[0]==0x47u?6u:5u))return LT48_FORMAT_ERROR;
        s->stage_full_blocks=word(data+1);s->stage_tail=word(data+3);
        s->stage_remaining=(size_t)word(data+1)*s->packet_size+word(data+3);
        if(s->stage_remaining==0u)
            return LT48_SAFETY_REJECTED;
        s->stage_total=s->stage_remaining;s->stage_done=0u;
        s->checked_stage=data[0]==0x47u;s->stage_failed=0;
        if(s->checked_stage){
            s->stage_width=data[5];
            if(!s->stage_width || s->stage_total%s->stage_width ||
               (s->stage_full_blocks && s->packet_size%s->stage_width))
                return LT48_FORMAT_ERROR;
            memset(s->reply,0,sizeof(s->reply));
        }
        break;
    default:return LT48_UNSUPPORTED;
    }
    if(status==LT48_OK)*out_transferred=size;
    return status;
}

static lt48_status transport_read_impl(void *context,uint8_t endpoint,
    unsigned char *data,size_t size,size_t *out_transferred) {
    lt48_parallel_owner_transport *s=context;
    if(s==NULL || data==NULL || out_transferred==NULL || endpoint!=0x88u ||
       size==0u)return LT48_INVALID_ARGUMENT;
    *out_transferred=0u;
    if(s->bulk_remaining){
        if(size!=s->bulk_remaining)return LT48_PROTOCOL_ERROR;
        lt48_status status=LT48_OK;
        for(size_t i=0;i<size && status==LT48_OK;i++)
            status=read_cycle(s,s->bulk_cycle,s->command_byte,data+i);
        if(status==LT48_OK){
            s->bulk_remaining=0u;
            *out_transferred=size;
            if(size==8192u && getenv("LT48_PARALLEL_OWNER_PROGRESS") &&
               (++s->read_blocks%16u)==0u)
                fprintf(stderr,"parallel READ: %u x 8192 bytes\n",s->read_blocks);
        }
        return status;
    }
    if(s->reply_size!=size)return LT48_PROTOCOL_ERROR;
    memcpy(data,s->reply,size);
    s->reply_size=0u;
    if(s->upgrade_packet_size){
        s->packet_size=512u;
        s->upgrade_packet_size=0;
    }
    *out_transferred=size;
    return LT48_OK;
}

static void discard_failed_transfer(lt48_parallel_owner_transport *s) {
    if(s==NULL)return;
    /* A failed read must not leave a synthetic reply or bulk reservation
     * blocking the independent cleanup session. This clears host bookkeeping,
     * not the physical error: cleanup still has to succeed on the wire. */
    s->reply_size=0u;
    s->bulk_remaining=0u;
    s->stage_remaining=0u;
    s->checked_stage=0;
    s->upgrade_packet_size=0;
}

static lt48_status transport_write(void *context,uint8_t endpoint,
    const unsigned char *data,size_t size,size_t *out_transferred) {
    lt48_status status=transport_write_impl(context,endpoint,data,size,out_transferred);
    if(status!=LT48_OK)discard_failed_transfer(context);
    return status;
}

static lt48_status transport_read(void *context,uint8_t endpoint,
    unsigned char *data,size_t size,size_t *out_transferred) {
    lt48_status status=transport_read_impl(context,endpoint,data,size,out_transferred);
    if(status!=LT48_OK)discard_failed_transfer(context);
    return status;
}

lt48_status lt48_parallel_owner_transport_open_mode(
    lt48_parallel_port *port,int byte_mode,unsigned timeout_ms,
    lt48_parallel_owner_transport **out_transport
) {
    if(port==NULL || out_transport==NULL || timeout_ms==0u || timeout_ms>60000u)
        return LT48_INVALID_ARGUMENT;
    *out_transport=calloc(1u,sizeof(**out_transport));
    if(*out_transport==NULL)return LT48_NO_MEMORY;
    (*out_transport)->port=port;
    (*out_transport)->timeout_ms=timeout_ms;
    (*out_transport)->packet_size=512u;
    (*out_transport)->byte_mode=byte_mode!=0;
    return LT48_OK;
}

lt48_status lt48_parallel_owner_transport_open(
    lt48_parallel_port *port,unsigned timeout_ms,
    lt48_parallel_owner_transport **out_transport
) {
    return lt48_parallel_owner_transport_open_mode(port,0,timeout_ms,
                                                   out_transport);
}

static void transport_progress(void *context,lt48_execution_stage stage,
    size_t completed,size_t total,unsigned phase,size_t index,size_t count) {
    lt48_parallel_owner_transport *s=context;
    lt48_parallel_progress_publish_internal(s->port,stage,completed,total,
                                            phase,index,count);
}

const lt48_protocol_transport *lt48_parallel_owner_transport_api(void) {
    static const lt48_protocol_transport api={
        .write=transport_write,.read=transport_read,
        .progress=transport_progress,.progress_stage=LT48_EXECUTION_READ_OPERATION
    };
    return &api;
}

lt48_status lt48_parallel_owner_transport_bulk(
    void *context,uint8_t endpoint,unsigned char *data,
    size_t size,unsigned timeout_ms,size_t *out_transferred
) {
    lt48_parallel_owner_transport *s=context;
    /* Shared chip owners use operation budgets above the discovery limit
     * (e.g. XP flash 120 s). Preserve that budget on either parallel backend. */
    if(s==NULL || data==NULL || out_transferred==NULL ||
       !timeout_ms)return LT48_INVALID_ARGUMENT;
    s->timeout_ms=timeout_ms;
    if(endpoint==2u || endpoint==4u)
        return transport_write(s,endpoint,data,size,out_transferred);
    if(endpoint==0x88u)
        return transport_read(s,endpoint,data,size,out_transferred);
    return LT48_UNSUPPORTED;
}

void lt48_parallel_owner_transport_close(lt48_parallel_owner_transport *transport) {
    free(transport);
}

static lt48_status release_after_finalization(void *context) {
    (void)context;
    /* The caller retains ppdev until the independent reset/idle check. */
    return LT48_OK;
}

static lt48_status identify_kind(lt48_parallel_port *port,unsigned kind,
    unsigned timeout_ms) {
    lt48_reader_identity identity={0};
    lt48_status status;
    if(kind==LT48_PARALLEL_KIND_UXP_BYTE){
        status=lt48_parallel_probe_with_flags(port,timeout_ms,0u,&identity);
        if(status==LT48_OK && strcmp(identity.model,"LabTool-48UXP"))
            return LT48_SAFETY_REJECTED;
        return status;
    }
    status=lt48_parallel_probe_with_flags(port,timeout_ms,
        LT48_PARALLEL_PROBE_STATUS_NIBBLE,&identity);
    if(status==LT48_OK && (strcmp(identity.model,"LabTool-48") ||
        strcmp(identity.firmware_version,"2.20")))return LT48_SAFETY_REJECTED;
    return status;
}

static lt48_status identify_transport(lt48_parallel_port *port,
    unsigned timeout_ms,unsigned *out_kind) {
    lt48_reader_identity identity={0};
    lt48_status status=lt48_parallel_probe_with_flags(port,timeout_ms,0u,
                                                        &identity);
    if(status==LT48_OK && !strcmp(identity.model,"LabTool-48UXP")){
        *out_kind=LT48_PARALLEL_KIND_UXP_BYTE;
        return LT48_OK;
    }
    status=identify_kind(port,LT48_PARALLEL_KIND_CLASSIC_NIBBLE,timeout_ms);
    if(status==LT48_OK)*out_kind=LT48_PARALLEL_KIND_CLASSIC_NIBBLE;
    return status;
}

lt48_status lt48_parallel_check_contacts(lt48_parallel_port *port,unsigned kind,
    const lt48_contact_check_profile *profile,unsigned timeout_ms,
    lt48_contact_check_result *out) {
    if(!port||!profile||!out||!timeout_ms||timeout_ms>60000u ||
       (kind!=LT48_PARALLEL_KIND_CLASSIC_NIBBLE &&
        kind!=LT48_PARALLEL_KIND_UXP_BYTE))return LT48_INVALID_ARGUMENT;
    memset(out,0,sizeof(*out));out->operation_status=LT48_SAFETY_REJECTED;
    out->cleanup_status=LT48_SAFETY_REJECTED;
    lt48_parallel_owner_transport *bridge=NULL;
    lt48_status status=identify_kind(port,kind,timeout_ms);
    if(status==LT48_OK)status=lt48_parallel_owner_transport_open_mode(
        port,kind==LT48_PARALLEL_KIND_UXP_BYTE,timeout_ms,&bridge);
    if(status==LT48_OK)status=lt48_contact_check_execute(
        profile,lt48_parallel_owner_transport_api(),bridge,out);
    else out->operation_status=status;
    /* Closing this adapter never releases or reopens the caller's ppdev. */
    lt48_parallel_owner_transport_close(bridge);
    return status;
}

static lt48_status send_reset_kind(lt48_parallel_port *port,unsigned kind,
    unsigned timeout_ms) {
    static const uint8_t reset[]={0x49u,0xaau,0x55u};
    if(kind==LT48_PARALLEL_KIND_UXP_BYTE)
        return lt48_parallel_send_command_internal(port,reset[0],reset+1,2u,
                                                   timeout_ms);
    lt48_status status=LT48_OK;
    for(size_t i=0;i<sizeof(reset) && status==LT48_OK;i++)
        status=lt48_parallel_monitor_send_internal(port,reset[i],timeout_ms);
    return status;
}

static lt48_status physical_finalization(lt48_parallel_port *port,
    unsigned kind,const unsigned char *idle,unsigned timeout_ms,int reidentify) {
    lt48_parallel_progress_publish_internal(port,LT48_EXECUTION_READ_RECOVERY,
        0u,3u,LT48_M37_CLEANUP_DEVICE_RESET,0u,3u);
    lt48_status status=reidentify?identify_kind(port,kind,timeout_ms):LT48_OK;
    if(status==LT48_OK)status=send_reset_kind(port,kind,timeout_ms);
    if(status==LT48_OK)status=identify_kind(port,kind,timeout_ms);
    if(status==LT48_OK){
        lt48_parallel_progress_publish_internal(port,LT48_EXECUTION_READ_RECOVERY,
            1u,3u,LT48_M37_CLEANUP_RESTORE_IDLE_DATA,1u,3u);
        status=(kind==LT48_PARALLEL_KIND_UXP_BYTE?
            lt48_parallel_byte_driver_fpga(port,idle,2778u,timeout_ms):
            lt48_parallel_monitor_driver_fpga(port,idle,2778u,timeout_ms));
    }
    if(status==LT48_OK){
        lt48_parallel_progress_publish_internal(port,LT48_EXECUTION_READ_RECOVERY,
            2u,3u,LT48_M37_CLEANUP_FINALIZE_CONTROLLER,2u,3u);
        status=identify_kind(port,kind,timeout_ms);
    }
    return status;
}

static lt48_status parallel_read_device(
    lt48_parallel_port *port,const lt48_installation *installation,
    size_t selected,unsigned kind,uint32_t start,uint32_t length,
    unsigned timeout_ms,unsigned char *out_data,size_t capacity,
    lt48_m37_snapshot_read_execution_result *out_result,
    const char *expected_plan
) {
    lt48_m37_resources *resources=NULL;
    lt48_protocol_plan *plan=NULL;
    lt48_m37_read_collector *collector=NULL;
    lt48_parallel_owner_transport *bridge=NULL;
    unsigned char *idle=NULL;
    size_t idle_size=0u;
    unsigned char sha[32];char hex[65];
    uint32_t read_start=0;
    const unsigned char *read_data=NULL;
    size_t read_size=0;
    lt48_status status;
    if(port==NULL || installation==NULL || out_data==NULL ||
       out_result==NULL || !length || capacity<length || timeout_ms==0u ||
       timeout_ms>60000u)return LT48_INVALID_ARGUMENT;
    memset(out_result,0,sizeof(*out_result));
    lt48_parallel_progress_publish_internal(port,LT48_EXECUTION_READ_OPERATION,
        0u,0u,0u,0u,0u);
    if(selected>=lt48_installation_device_count(installation))
        return LT48_NOT_FOUND;
    status=lt48_m37_resources_open(installation,selected,&resources);
    if(status==LT48_OK)status=lt48_m37_resources_build_read_plan(
        resources,start,length,&plan);
    if(status==LT48_OK && expected_plan!=NULL)
        status=lt48_protocol_plan_sha256(plan,sha);
    if(status==LT48_OK && expected_plan!=NULL){
        for(unsigned i=0;i<32u;i++)snprintf(hex+2u*i,3u,"%02x",sha[i]);
        if(strcmp(hex,expected_plan))status=LT48_SAFETY_REJECTED;
    }
    if(status==LT48_OK)status=lt48_installation_idle_fpga(
        lt48_installation_path(installation),&idle,&idle_size);
    if(status==LT48_OK && idle_size!=2778u)status=LT48_SAFETY_REJECTED;
    if(status==LT48_OK)status=lt48_m37_read_collector_create(plan,&collector);
    if(status==LT48_OK)status=identify_kind(port,kind,timeout_ms);
    if(status==LT48_OK)status=lt48_parallel_owner_transport_open_mode(
        port,kind==LT48_PARALLEL_KIND_UXP_BYTE,timeout_ms,&bridge);
    if(status==LT48_OK){
        const lt48_cleanup_action release={
            "release-interface",release_after_finalization,NULL
        };
        lt48_cleanup_result phases[16]={0};
        status=lt48_m37_snapshot_read_execute_injected(resources,plan,
            lt48_parallel_owner_transport_api(),bridge,collector,&release,
            phases,16u,out_result);
    }
    if(bridge!=NULL){
        lt48_status cleanup=physical_finalization(port,kind,idle,timeout_ms,
                                                    status!=LT48_OK);
        if(cleanup!=LT48_OK)status=LT48_CLEANUP_FAILED;
    }
    if(status==LT48_OK)status=lt48_m37_read_collector_data(
        collector,&read_start,&read_data,&read_size);
    if(status==LT48_OK && (read_start!=start || read_size!=length))
        status=LT48_PROTOCOL_ERROR;
    if(status==LT48_OK)memcpy(out_data,read_data,read_size);
    if(status==LT48_OK)
        lt48_parallel_progress_publish_internal(port,LT48_EXECUTION_COMPLETE,
            out_result->operation_completed_transactions,
            lt48_protocol_plan_transaction_count(plan),0u,0u,0u);
    lt48_parallel_owner_transport_close(bridge);
    lt48_m37_read_collector_close(collector);
    lt48_protocol_plan_close(plan);
    lt48_m37_resources_close(resources);
    free(idle);
    return status;
}

lt48_status lt48_parallel_read_device_kind(
    lt48_parallel_port *port,const lt48_installation *installation,
    size_t device_index,unsigned kind,uint32_t start,uint32_t length,
    unsigned timeout_ms,unsigned char *out_data,size_t capacity,
    lt48_m37_snapshot_read_execution_result *out_result
) {
    return parallel_read_device(port,installation,device_index,kind,start,
        length,timeout_ms,out_data,capacity,out_result,NULL);
}

lt48_status lt48_parallel_read_device(
    lt48_parallel_port *port,const lt48_installation *installation,
    size_t device_index,uint32_t start,uint32_t length,unsigned timeout_ms,
    unsigned char *out_data,size_t capacity,
    lt48_m37_snapshot_read_execution_result *out_result
) {
    unsigned kind=0u;
    lt48_status status=identify_transport(port,timeout_ms,&kind);
    if(status!=LT48_OK)return status;
    return parallel_read_device(port,installation,device_index,kind,start,length,
        timeout_ms,out_data,capacity,out_result,NULL);
}

static lt48_status read_verified_eprom(
    lt48_parallel_port *port,const lt48_installation *installation,
    unsigned timeout_ms,unsigned char *out_data,size_t capacity,
    lt48_m37_snapshot_read_execution_result *out_result,
    const char *vendor,const char *model,uint32_t bytes,const char *expected_plan
) {
    size_t selected=0u,matches=0u;
    if(installation==NULL)return LT48_INVALID_ARGUMENT;
    for(size_t i=0;i<lt48_installation_device_count(installation);i++){
        lt48_catalogue_entry entry;
        lt48_status status=lt48_installation_get_device(installation,i,&entry);
        if(status!=LT48_OK)return status;
        if(strcmp(entry.vendor,vendor) ||
           strcmp((const char *)entry.device_name,model))continue;
        selected=i;++matches;
    }
    if(matches!=1u)return LT48_NOT_FOUND;
    return parallel_read_device(port,installation,selected,
        LT48_PARALLEL_KIND_CLASSIC_NIBBLE,0u,bytes,timeout_ms,
        out_data,capacity,out_result,expected_plan);
}

lt48_status lt48_parallel_read_27128(
    lt48_parallel_port *port,const lt48_installation *installation,
    unsigned timeout_ms,unsigned char *out_data,size_t capacity,
    lt48_m37_snapshot_read_execution_result *out_result
) {
    return read_verified_eprom(port,installation,timeout_ms,out_data,capacity,
        out_result,"AMD","Am27128",16384u,
        "012cadc6608fa1f16c15e379a4434139da8005f0d4f6d2abd37d6e7249b01cda");
}

lt48_status lt48_parallel_read_27512(
    lt48_parallel_port *port,const lt48_installation *installation,
    unsigned timeout_ms,unsigned char *out_data,size_t capacity,
    lt48_m37_snapshot_read_execution_result *out_result
) {
    return read_verified_eprom(port,installation,timeout_ms,out_data,capacity,
        out_result,"OKI","MSM27512AS",65536u,
        "6245892e4c191a1a58e3cad219c1a56c8f1c8b8bf8766d76e11c3098e3db050a");
}
