#include "lora_mesh.h"
#include <stdio.h>
#include <string.h>
#include <time.h> // 引入time.h

// 辅助函数：初始化路由表
void init_routing_table_relay(relay_node_t* node) {
    for (int i = 0; i < MAX_ROUTING_TABLE_SIZE; ++i) {
        node->routing_table[i].is_valid = false;
    }
    node->routing_table_count = 0;
}

// 辅助函数：查找路由表条目
routing_table_entry_t* find_routing_entry_relay(relay_node_t* node, uint32_t dest_addr) {
    for (int i = 0; i < node->routing_table_count; ++i) {
        if (node->routing_table[i].dest_addr == dest_addr && node->routing_table[i].is_valid) {
            return &node->routing_table[i];
        }
    }
    return NULL;
}

// 辅助函数：更新或添加路由表条目
void update_routing_entry_relay(relay_node_t* node, uint32_t dest_addr, uint32_t next_hop_addr, uint8_t hop_count, uint32_t sequence_num) {
    routing_table_entry_t* entry = find_routing_entry_relay(node, dest_addr);
    if (entry) {
        // 如果找到现有条目，检查是否需要更新
        if (sequence_num > entry->sequence_num || (sequence_num == entry->sequence_num && hop_count < entry->hop_count)) {
            entry->next_hop_addr = next_hop_addr;
            entry->hop_count = hop_count;
            entry->sequence_num = sequence_num;
            entry->last_active_time = time(NULL);
            printf("中继 [0x%X] 更新路由到 [0x%X]: 下一跳 0x%X, 跳数 %d, 序列号 %u\n", 
                   node->address, dest_addr, next_hop_addr, hop_count, sequence_num);
        }
    } else {
        // 如果没有找到，添加新条目
        if (node->routing_table_count < MAX_ROUTING_TABLE_SIZE) {
            entry = &node->routing_table[node->routing_table_count++];
            entry->dest_addr = dest_addr;
            entry->next_hop_addr = next_hop_addr;
            entry->hop_count = hop_count;
            entry->sequence_num = sequence_num;
            entry->last_active_time = time(NULL);
            entry->is_valid = true;
            printf("中继 [0x%X] 添加路由到 [0x%X]: 下一跳 0x%X, 跳数 %d, 序列号 %u\n", 
                   node->address, dest_addr, next_hop_addr, hop_count, sequence_num);
        } else {
            printf("中继 [0x%X] 路由表已满，无法添加新路由到 [0x%X]\n", node->address, dest_addr);
        }
    }
}

/**
 * @brief 初始化中继节点
 * 
 * @param address 节点的唯一地址
 * @param energy 初始剩余电量
 * @param hops 到核心的跳数
 * @param link_valid 到核心的链路是否有效
 * @return relay_node_t 初始化后的节点实例
 */
relay_node_t init_relay_node(uint32_t address, uint8_t energy, uint8_t hops, bool link_valid) {
    relay_node_t node;
    node.address = address;
    node.remaining_energy = energy;
    node.hops_to_core = hops;
    node.core_link_valid = link_valid;
    node.neighbor_count = 0;
    node.current_sequence_num = 0; // 初始化序列号
    init_routing_table_relay(&node); // 初始化路由表
    printf("中继节点 [0x%X] 已初始化。电量: %d%%, 到核心跳数: %d, 链路状态: %s\n", 
           address, energy, hops, link_valid ? "有效" : "无效");
    return node;
}

/**
 * @brief 中继节点接收终端的入网申请
 * 
 * @param node 指向中继节点的指针
 * @param request 指向收到的入网申请帧的指针
 */
void relay_receive_join_request(relay_node_t* node, terminal_join_request_frame_t* request) {
    printf("中继节点 [0x%X] 收到来自终端 [0x%X] 的入网申请。\n", node->address, request->terminal_addr);

    // 根据文档，中继需确认“到核心链路有效”
    if (node->core_link_valid) {
        printf("  - 链路有效，准备回复响应。\n");
        relay_send_join_response(node, request->terminal_addr);
    } else {
        printf("  - 到核心链路无效，忽略该申请。\n");
    }
}

/**
 * @brief 中继向终端发送入网响应
 * 
 * @param node 指向中继节点的指针
 * @param terminal_addr 目标终端的地址
 */
void relay_send_join_response(relay_node_t* node, uint32_t terminal_addr) {
    join_response_frame_t response;
    response.header.type = FRAME_TYPE_JOIN_RESPONSE;
    response.header.source_addr = node->address;
    response.header.dest_addr = terminal_addr; // 定向发送给终端

    response.relay_addr = node->address;
    response.remaining_energy = node->remaining_energy;
    response.hops_to_core = node->hops_to_core;
    // RSSI值应由物理层在接收时测量，此处为模拟值
    response.rssi = -75; // 假设一个较好的信号强度

    printf("中继节点 [0x%X] 正在向终端 [0x%X] 发送入网响应。\n", node->address, terminal_addr);
    // 此处应有实际的LoRa定向发送函数
    // send_lora_frame_unicast(&response, sizeof(response));
}

/**
 * @brief 中继接收终端的入网确认
 * 
 * @param node 指向中继节点的指针
 * @param confirm 指向收到的确认帧的指针
 */
void relay_receive_join_confirm(relay_node_t* node, join_confirm_frame_t* confirm) {
    printf("中继节点 [0x%X] 收到终端 [0x%X] 的入网确认。\n", node->address, confirm->header.source_addr);

    if (confirm->selected_relay_addr == node->address) {
        printf("  - 终端已选择本节点作为下一跳。物理接入完成。\n");
        // 根据文档，此时中继会回复“入网成功帧”
        join_success_frame_t success_frame;
        success_frame.header.type = FRAME_TYPE_JOIN_SUCCESS;
        success_frame.header.source_addr = node->address;
        success_frame.header.dest_addr = confirm->header.source_addr;
        printf("中继节点 [0x%X] 向终端 [0x%X] 发送入网成功帧。\n", node->address, confirm->header.source_addr);
        // send_lora_frame_unicast(&success_frame, sizeof(success_frame));
        
        // 下一步应由中继发起AODV-RREQ流程，为终端建立到核心的完整路由
        printf("  - (下一步) 中继将为终端 [0x%X] 发起AODV路由请求...\n", confirm->header.source_addr);
        // 为新加入的终端在路由表中添加条目
        update_routing_entry_relay(node, confirm->header.source_addr, confirm->header.source_addr, 1, 0); // 假设终端序列号从0开始

    } else {
        printf("  - 终端选择了其他中继，本节点无需操作。\n");
    }
}

// 中继接收路由请求 (RREQ)
void relay_receive_rreq(relay_node_t* node, rreq_frame_t* rreq) {
    printf("中继 [0x%X] 收到来自 0x%X 的RREQ，目的 0x%X, 源 0x%X, 源序列号 %u, 跳数 %d\n", 
           node->address, rreq->header.source_addr, rreq->dest_addr, rreq->orig_addr, rreq->orig_sequence_num, rreq->hop_count);

    // 更新或添加源节点的路由信息
    update_routing_entry_relay(node, rreq->orig_addr, rreq->header.source_addr, rreq->hop_count + 1, rreq->orig_sequence_num);

    // 如果是目的节点，则发送RREP
    if (rreq->dest_addr == node->address) {
        printf("中继 [0x%X] 是RREQ的目的节点，发送RREP\n", node->address);
        // 构建并发送RREP
        // relay_send_rrep(node, rreq->orig_addr, rreq->dest_addr, rreq->orig_sequence_num, node->current_sequence_num, 0);
    } else {
        // 转发RREQ
        printf("中继 [0x%X] 转发RREQ到 0x%X\n", node->address, rreq->dest_addr);
        // 实际网络中会修改RREQ的跳数并转发
        // rreq->hop_count++;
        // send_lora_frame_broadcast(rreq, sizeof(rreq_frame_t));
    }
}

// 中继接收路由回复 (RREP)
void relay_receive_rrep(relay_node_t* node, rrep_frame_t* rrep) {
    printf("中继 [0x%X] 收到来自 0x%X 的RREP，目的 0x%X, 源 0x%X, 跳数 %d, 序列号 %u\n", 
           node->address, rrep->header.source_addr, rrep->dest_addr, rrep->orig_addr, rrep->hop_count, rrep->dest_sequence_num);

    // 更新或添加目的节点的路由信息
    update_routing_entry_relay(node, rrep->dest_addr, rrep->header.source_addr, rrep->hop_count + 1, rrep->dest_sequence_num);

    // 如果是RREQ的源节点，则处理RREP
    if (rrep->orig_addr == node->address) {
        printf("中继 [0x%X] 是RREP的源节点，处理RREP\n", node->address);
        // 处理RREP，更新到目的地的路由
    } else {
        // 转发RREP
        printf("中继 [0x%X] 转发RREP到 0x%X\n", node->address, rrep->orig_addr);
        // 实际网络中会修改RREP的跳数并转发
        // rrep->hop_count++;
        // send_lora_frame_unicast(rrep, sizeof(rrep_frame_t), get_next_hop_for_orig(rrep->orig_addr));
    }
}

// 中继发送路由错误 (RERR)
void relay_send_rerr(relay_node_t* node, uint32_t broken_link_dest_addr) {
    printf("中继 [0x%X] 检测到到 0x%X 的链路断开，发送RERR\n", node->address, broken_link_dest_addr);
    // 实际网络中会构建并发送一个RERR帧
}