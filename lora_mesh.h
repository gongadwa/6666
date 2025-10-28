#ifndef LORA_MESH_H
#define LORA_MESH_H

#include <stdint.h>
#include <stdbool.h>

// 1. 核心常量定义 (根据文档)
#define CORE_NODE_ADDRESS 0x00000000
#define MAX_HOPS 4
#define ROUTE_LIFETIME_S 300
#define RESPONSE_TIMEOUT_S 3
#define MIN_RSSI_THRESHOLD -85
#define MIN_ENERGY_THRESHOLD 50
#define MAX_PAYLOAD_SIZE 64 // 定义最大数据载荷大小

// 2. 帧类型标识 (根据文档)
typedef enum {
    FRAME_TYPE_CORE_HEARTBEAT = 0x0000,
    FRAME_TYPE_RELAY_NEIGHBOR_PROBE = 0x0006,
    FRAME_TYPE_RELAY_PRE_JOIN = 0x0007,
    FRAME_TYPE_TERMINAL_JOIN_REQUEST = 0x0001,
    FRAME_TYPE_JOIN_RESPONSE = 0x0002,
    FRAME_TYPE_JOIN_CONFIRM = 0x0008, // 假设一个入网确认帧类型
    FRAME_TYPE_JOIN_SUCCESS = 0x0009, // 假设一个入网成功帧类型
    FRAME_TYPE_AODV_RREQ = 0x0101,
    FRAME_TYPE_AODV_RREP = 0x0102,
    FRAME_TYPE_AODV_RERR = 0x0103,
    FRAME_TYPE_AODV_HELLO = 0x0104,
} frame_type_t;

// 3. 节点类型定义
typedef enum {
    NODE_TYPE_CORE,
    NODE_TYPE_RELAY,
    NODE_TYPE_TERMINAL
} node_type_t;

// 4. 基础数据结构
// LoRa通用帧头部
typedef struct {
    frame_type_t type;
    uint32_t source_addr;
    uint32_t dest_addr;
} lora_frame_header_t;

// 终端入网申请帧
typedef struct {
    lora_frame_header_t header;
    uint32_t terminal_addr;
} terminal_join_request_frame_t;

// 入网响应帧 (由中继或核心发出)
typedef struct {
    lora_frame_header_t header;
    uint32_t relay_addr;
    uint8_t remaining_energy;
    uint8_t hops_to_core;
    int8_t rssi;
} join_response_frame_t;

// 终端入网确认帧
typedef struct {
    lora_frame_header_t header;
    uint32_t selected_relay_addr;
} join_confirm_frame_t;

// 入网成功帧
typedef struct {
    lora_frame_header_t header;
} join_success_frame_t;

// 新增帧类型
#define FRAME_TYPE_RREQ                 0x10 // 路由请求
#define FRAME_TYPE_RREP                 0x11 // 路由回复
#define FRAME_TYPE_RERR                 0x12 // 路由错误
#define FRAME_TYPE_DATA                 0x20 // 数据帧

// 路由表条目结构
typedef struct {
    uint32_t dest_addr;         // 目的节点地址
    uint32_t next_hop_addr;     // 下一跳节点地址
    uint8_t hop_count;          // 到目的节点的跳数
    uint32_t sequence_num;      // 目的节点序列号
    time_t last_active_time;    // 最后活跃时间，用于判断路由是否过期
    bool is_valid;              // 路由是否有效
} routing_table_entry_t;

// 路由请求 (RREQ) 帧结构
typedef struct {
    lora_frame_header_t header;
    uint32_t orig_addr;       // RREQ发起者地址
    uint32_t orig_sequence_num; // RREQ发起者序列号
    uint32_t dest_addr;         // 目的节点地址
    uint32_t dest_sequence_num; // 目的节点序列号
    uint8_t hop_count;          // 跳数
    uint32_t rreq_id;           // RREQ ID，用于识别RREQ副本
} rreq_frame_t;

// 路由回复 (RREP) 帧结构
typedef struct {
    lora_frame_header_t header;
    uint32_t orig_addr;       // RREP发起者地址 (即目的节点)
    uint32_t orig_sequence_num; // RREP发起者序列号
    uint32_t dest_addr;         // RREP目的节点地址 (即RREQ发起者)
    uint32_t dest_sequence_num; // RREP目的节点序列号
    uint8_t hop_count;          // 跳数
} rrep_frame_t;

// 路由错误 (RERR) 帧结构
typedef struct {
    lora_frame_header_t header;
    uint32_t unreachable_dest_addr; // 不可达目的节点地址
    uint32_t unreachable_dest_sequence_num; // 不可达目的节点序列号
} rerr_frame_t;

// 数据帧结构
typedef struct {
    lora_frame_header_t header;
    uint8_t payload[MAX_PAYLOAD_SIZE]; // 数据载荷
    uint16_t payload_len;
} data_frame_t;


// 路由表条目 (终端节点使用)
typedef struct {
    uint32_t next_hop_addr;
    bool is_valid;
} terminal_routing_table_entry_t;

// 邻居节点表条目 (中继节点使用)
typedef struct {
    uint32_t neighbor_addr;
    int8_t rssi;
    bool is_link_valid; // 到核心的链路是否有效
}
 relay_neighbor_table_entry_t;


// 5. 节点状态结构
#define MAX_ROUTING_TABLE_SIZE 10 // 终端路由表最大条目数

// 终端节点
typedef struct {
    uint32_t address;
    uint32_t current_sequence_num; // 当前序列号
    routing_table_entry_t routing_table[MAX_ROUTING_TABLE_SIZE]; // 路由表
    uint8_t routing_table_count; // 路由表当前条目数
    join_response_frame_t responses[10]; // 用于暂存收到的响应
    uint8_t response_count;
} terminal_node_t;

// 中继节点
typedef struct {
    uint32_t address;
    uint32_t current_sequence_num; // 当前序列号
    uint8_t remaining_energy;
    uint8_t hops_to_core;
    bool core_link_valid;
    relay_neighbor_table_entry_t neighbor_table[20];
    uint8_t neighbor_count;
    routing_table_entry_t routing_table[MAX_ROUTING_TABLE_SIZE]; // 路由表
    uint8_t routing_table_count; // 路由表当前条目数
} relay_node_t;


// 6. 函数原型
// 初始化函数
terminal_node_t init_terminal_node(uint32_t address);
relay_node_t init_relay_node(uint32_t address, uint8_t energy, uint8_t hops, bool link_valid);

// 终端节点行为
void terminal_broadcast_join_request(terminal_node_t* node);
void terminal_receive_join_response(terminal_node_t* node, join_response_frame_t* response);
relay_node_t* terminal_select_best_relay(terminal_node_t* node, relay_node_t relays[], int relay_count);
void terminal_send_join_confirm(terminal_node_t* node, uint32_t relay_addr);

// 中继节点行为
void relay_receive_join_request(relay_node_t* node, terminal_join_request_frame_t* request);
void relay_send_join_response(relay_node_t* node, uint32_t terminal_addr);
void relay_receive_join_confirm(relay_node_t* node, join_confirm_frame_t* confirm);

#endif // LORA_MESH_H