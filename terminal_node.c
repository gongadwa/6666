#include "lora_mesh.h"
#include <stdio.h>
#include <string.h>
#include <time.h> // 引入time.h

// 辅助函数：初始化路由表
void init_routing_table(terminal_node_t* node) {
    for (int i = 0; i < MAX_ROUTING_TABLE_SIZE; ++i) {
        node->routing_table[i].is_valid = false;
    }
    node->routing_table_count = 0;
}

// 辅助函数：查找路由表条目
routing_table_entry_t* find_routing_entry(terminal_node_t* node, uint32_t dest_addr) {
    for (int i = 0; i < node->routing_table_count; ++i) {
        if (node->routing_table[i].dest_addr == dest_addr && node->routing_table[i].is_valid) {
            return &node->routing_table[i];
        }
    }
    return NULL;
}

// 辅助函数：更新或添加路由表条目
void update_routing_entry(terminal_node_t* node, uint32_t dest_addr, uint32_t next_hop_addr, uint8_t hop_count, uint32_t sequence_num) {
    routing_table_entry_t* entry = find_routing_entry(node, dest_addr);
    if (entry) {
        // 如果找到现有条目，检查是否需要更新
        if (sequence_num > entry->sequence_num || (sequence_num == entry->sequence_num && hop_count < entry->hop_count)) {
            entry->next_hop_addr = next_hop_addr;
            entry->hop_count = hop_count;
            entry->sequence_num = sequence_num;
            entry->last_active_time = time(NULL);
            printf("终端 [0x%X] 更新路由到 [0x%X]: 下一跳 0x%X, 跳数 %d, 序列号 %u\n", 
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
            printf("终端 [0x%X] 添加路由到 [0x%X]: 下一跳 0x%X, 跳数 %d, 序列号 %u\n", 
                   node->address, dest_addr, next_hop_addr, hop_count, sequence_num);
        } else {
            printf("终端 [0x%X] 路由表已满，无法添加新路由到 [0x%X]\n", node->address, dest_addr);
        }
    }
}

/**
 * @brief 初始化终端节点
 * 
 * @param address 节点的唯一地址
 * @return terminal_node_t 初始化后的节点实例
 */
terminal_node_t init_terminal_node(uint32_t address) {
    terminal_node_t node;
    node.address = address;
    node.current_sequence_num = 0;
    node.response_count = 0;
    init_routing_table(&node); // 初始化路由表
    printf("终端节点 [0x%X] 已初始化。\n", address);
    return node;
}

/**
 * @brief 终端节点广播入网申请
 * 
 * @param node 指向终端节点的指针
 */
void terminal_broadcast_join_request(terminal_node_t* node) {
    terminal_join_request_frame_t request;
    request.header.type = FRAME_TYPE_TERMINAL_JOIN_REQUEST;
    request.header.source_addr = node->address;
    request.header.dest_addr = 0xFFFFFFFF; // 广播地址
    request.terminal_addr = node->address;

    printf("终端节点 [0x%X] 正在广播入网申请...\n", node->address);
    // 此处应有实际的LoRa发送函数
    // send_lora_frame(&request, sizeof(request));
}

/**
 * @brief 终端节点接收并存储来自中继的入网响应
 * 
 * @param node 指向终端节点的指针
 * 
 * @param response 指向收到的响应帧的指针
 */
void terminal_receive_join_response(terminal_node_t* node, join_response_frame_t* response) {
    if (node->response_count < 10) {
        node->responses[node->response_count++] = *response;
        printf("终端节点 [0x%X] 收到来自中继 [0x%X] 的响应。RSSI: %d, 电量: %d%%, 跳数: %d\n", 
               node->address, response->relay_addr, response->rssi, response->remaining_energy, response->hops_to_core);
    } else {
        printf("终端节点 [0x%X] 的响应缓冲区已满。\n", node->address);
    }
}

/**
 * @brief 根据设计文档的优先级规则，从收到的响应中筛选最优中继
 * 
 * @param node 指向终端节点的指针
 * @return join_response_frame_t* 指向最优中继响应的指针，如果没有合适的则返回NULL
 */
join_response_frame_t* terminal_select_best_relay_response(terminal_node_t* node) {
    join_response_frame_t* best_response = NULL;

    printf("终端节点 [0x%X] 正在从 %d 个响应中筛选最优中继...\n", node->address, node->response_count);

    for (int i = 0; i < node->response_count; ++i) {
        join_response_frame_t* current_response = &node->responses[i];

        // 规则1: RSSI 必须 >= -85dBm
        if (current_response->rssi < MIN_RSSI_THRESHOLD) {
            printf("  - 候选 [0x%X] RSSI (%d) 过低，已忽略。\n", current_response->relay_addr, current_response->rssi);
            continue;
        }

        if (best_response == NULL) {
            best_response = current_response;
            continue;
        }

        // 规则2: 比较RSSI (越高越好)
        if (current_response->rssi > best_response->rssi) {
            best_response = current_response;
            continue;
        }

        // 规则3: 如果RSSI相同，比较剩余电量 (越高越好)
        if (current_response->rssi == best_response->rssi) {
            if (current_response->remaining_energy > best_response->remaining_energy) {
                best_response = current_response;
                continue;
            }

            // 规则4: 如果电量也相同，比较到核心的跳数 (越低越好)
            if (current_response->remaining_energy == best_response->remaining_energy) {
                if (current_response->hops_to_core < best_response->hops_to_core) {
                    best_response = current_response;
                }
            }
        }
    }

    return best_response;
}

/**
 * @brief 终端向选定的最优中继发送入网确认帧
 * 
 * @param node 指向终端节点的指针
 * @param relay_addr 选定的中继地址
 */
void terminal_send_join_confirm(terminal_node_t* node, uint32_t relay_addr) {
    join_confirm_frame_t confirm_frame;
    confirm_frame.header.type = FRAME_TYPE_JOIN_CONFIRM;
    confirm_frame.header.source_addr = node->address;
    confirm_frame.header.dest_addr = relay_addr;
    confirm_frame.selected_relay_addr = relay_addr;

    // 更新本地路由表
    // node->routing_table.next_hop_addr = relay_addr;
    // node->routing_table.is_valid = true;
    update_routing_entry(node, relay_addr, relay_addr, 1, node->current_sequence_num); // 假设入网中继是1跳

    printf("终端节点 [0x%X] 已选择中继 [0x%X] 作为下一跳，并发送入网确认。\n", node->address, relay_addr);
    // 此处应有实际的LoRa定向发送函数
    // send_lora_frame_unicast(&confirm_frame, sizeof(confirm_frame));
}

// 终端发起路由请求 (RREQ)
void terminal_send_rreq(terminal_node_t* node, uint32_t dest_addr) {
    node->current_sequence_num++; // 增加序列号
    printf("终端 [0x%X] 发起RREQ到 [0x%X]，序列号 %u\n", node->address, dest_addr, node->current_sequence_num);
    // 实际网络中会构建并发送一个RREQ帧
}

// 终端接收路由回复 (RREP)
void terminal_receive_rrep(terminal_node_t* node, rrep_frame_t* rrep) {
    printf("终端 [0x%X] 收到来自 0x%X 的RREP，目的 0x%X, 跳数 %d, 序列号 %u\n", 
           node->address, rrep->header.source_addr, rrep->dest_addr, rrep->hop_count, rrep->dest_sequence_num);
    // 更新路由表
    update_routing_entry(node, rrep->dest_addr, rrep->header.source_addr, rrep->hop_count, rrep->dest_sequence_num);
}

// 终端发送数据帧
void terminal_send_data(terminal_node_t* node, uint32_t dest_addr, uint8_t* payload, uint16_t payload_len) {
    routing_table_entry_t* route = find_routing_entry(node, dest_addr);
    if (route && route->is_valid) {
        printf("终端 [0x%X] 通过下一跳 [0x%X] 发送数据到 [0x%X]\n", node->address, route->next_hop_addr, dest_addr);
        // 实际网络中会构建并发送一个DATA帧
    } else {
        printf("终端 [0x%X] 没有到 [0x%X] 的有效路由，需要发起RREQ\n", node->address, dest_addr);
        terminal_send_rreq(node, dest_addr);
    }
}