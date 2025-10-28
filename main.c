#include <stdio.h>
#include "lora_mesh.h"

// 声明外部定义的函数
terminal_node_t init_terminal_node(uint32_t address);
relay_node_t init_relay_node(uint32_t address, uint8_t energy, uint8_t hops, bool link_valid);
void terminal_broadcast_join_request(terminal_node_t* node);
void terminal_receive_join_response(terminal_node_t* node, join_response_frame_t* response);
join_response_frame_t* terminal_select_best_relay_response(terminal_node_t* node);
void terminal_send_join_confirm(terminal_node_t* node, uint32_t relay_addr);
void relay_receive_join_request(relay_node_t* node, terminal_join_request_frame_t* request);
void relay_receive_join_confirm(relay_node_t* node, join_confirm_frame_t* confirm);
void terminal_send_rreq(terminal_node_t* node, uint32_t dest_addr);
void terminal_receive_rrep(terminal_node_t* node, rrep_frame_t* rrep);
void terminal_send_data(terminal_node_t* node, uint32_t dest_addr, uint8_t* payload, uint16_t payload_len);
void relay_receive_rreq(relay_node_t* node, rreq_frame_t* rreq);
void relay_receive_rrep(relay_node_t* node, rrep_frame_t* rrep);
void relay_send_rerr(relay_node_t* node, uint32_t broken_link_dest_addr);


/**
 * @brief 模拟LoRa网络中的帧传输
 * 
 * @param frame 待发送的帧
 * @param relays 中继节点数组
 * @param relay_count 中继节点数量
 * @param terminal 终端节点
 */
void simulate_network_transmission(void* frame, relay_node_t relays[], int relay_count, terminal_node_t* terminal) {
    lora_frame_header_t* header = (lora_frame_header_t*)frame;

    // 模拟广播
    if (header->dest_addr == 0xFFFFFFFF) {
        printf("\n--- 网络模拟：广播帧 (类型: 0x%X) ---\n", header->type);
        if (header->type == FRAME_TYPE_TERMINAL_JOIN_REQUEST) {
            for (int i = 0; i < relay_count; ++i) {
                relay_receive_join_request(&relays[i], (terminal_join_request_frame_t*)frame);
            }
        } else if (header->type == FRAME_TYPE_RREQ) {
            for (int i = 0; i < relay_count; ++i) {
                relay_receive_rreq(&relays[i], (rreq_frame_t*)frame);
            }
        }
    }
    // 模拟单播
    else {
        printf("\n--- 网络模拟：单播帧 (类型: 0x%X, 从 0x%X 到 0x%X) ---\n", header->type, header->source_addr, header->dest_addr);
        if (header->type == FRAME_TYPE_JOIN_RESPONSE) {
            terminal_receive_join_response(terminal, (join_response_frame_t*)frame);
        } else if (header->type == FRAME_TYPE_JOIN_CONFIRM) {
            for (int i = 0; i < relay_count; ++i) {
                if (relays[i].address == header->dest_addr) {
                    relay_receive_join_confirm(&relays[i], (join_confirm_frame_t*)frame);
                    break;
                }
            }
        } else if (header->type == FRAME_TYPE_RREP) {
            if (terminal->address == header->dest_addr) {
                terminal_receive_rrep(terminal, (rrep_frame_t*)frame);
            } else {
                for (int i = 0; i < relay_count; ++i) {
                    if (relays[i].address == header->dest_addr) {
                        relay_receive_rrep(&relays[i], (rrep_frame_t*)frame);
                        break;
                    }
                }
            }
        } else if (header->type == FRAME_TYPE_DATA) {
            // 模拟数据帧传输，这里简化处理，直接打印
            printf("数据帧从 0x%X 到 0x%X, 内容: %s\n", header->source_addr, header->dest_addr, (char*)((data_frame_t*)frame)->payload);
        }
    }
}

int main() {
    printf("========== LoRa多跳网络场景2模拟开始 ==========\n\n");

    // 1. 初始化节点
    printf("--- 步骤1: 初始化所有节点 ---\n");
    terminal_node_t terminal = init_terminal_node(0xABCDE001);
    relay_node_t relays[] = {
        init_relay_node(0x20000001, 90, 2, true),      // 候选1: 各项指标良好
        init_relay_node(0x20000002, 70, 1, true),      // 候选2: 跳数更优
        init_relay_node(0x20000003, 95, 2, true),      // 候选3: 电量更优
        init_relay_node(0x20000004, 80, 3, false),     // 候选4: 链路无效，将被忽略
        init_relay_node(0x20000005, 40, 1, true),      // 候选5: 电量低于阈值，但未在规则中体现，此处作为对比
        init_relay_node(0x20000006, 90, 2, true)       // 候选6: 与候选1的RSSI相同，用于测试第二、三优先级
    };
    int relay_count = sizeof(relays) / sizeof(relay_node_t);

    // 2. 终端广播入网申请
    printf("\n--- 步骤2: 终端广播入网申请 ---\n");
    terminal_broadcast_join_request(&terminal);

    // 3. 模拟中继接收并响应
    printf("\n--- 步骤3: 中继节点处理申请并回复响应 ---\n");
    terminal_join_request_frame_t join_req_frame;
    join_req_frame.header.type = FRAME_TYPE_TERMINAL_JOIN_REQUEST;
    join_req_frame.header.source_addr = terminal.address;
    join_req_frame.header.dest_addr = 0xFFFFFFFF;
    join_req_frame.terminal_addr = terminal.address;

    // 模拟网络传输，所有中继都会收到
    for (int i = 0; i < relay_count; ++i) {
        // 模拟不同RSSI
        int8_t rssi = -80;
        if (i == 1) rssi = -75; // 中继2 RSSI更高
        if (i == 2) rssi = -80; // 中继3 RSSI与1相同
        if (i == 5) rssi = -80; // 中继6 RSSI与1相同

        if (relays[i].core_link_valid) {
            join_response_frame_t resp;
            resp.header.type = FRAME_TYPE_JOIN_RESPONSE;
            resp.header.source_addr = relays[i].address;
            resp.header.dest_addr = terminal.address;
            resp.relay_addr = relays[i].address;
            resp.remaining_energy = relays[i].remaining_energy;
            resp.hops_to_core = relays[i].hops_to_core;
            resp.rssi = rssi;
            simulate_network_transmission(&resp, relays, relay_count, &terminal);
        }
    }

    // 4. 终端筛选最优中继
    printf("\n--- 步骤4: 终端立即筛选最优中继 ---\n");
    join_response_frame_t* best_relay_response = terminal_select_best_relay_response(&terminal);

    // 5. 终端发送入网确认
    printf("\n--- 步骤5: 终端向最优中继发送确认 ---\n");
    if (best_relay_response) {
        printf("\n最优中继为 [0x%X]，RSSI: %d, 电量: %d%%, 跳数: %d\n", 
               best_relay_response->relay_addr, best_relay_response->rssi, best_relay_response->remaining_energy, best_relay_response->hops_to_core);
        
        terminal_send_join_confirm(&terminal, best_relay_response->relay_addr);

        // 模拟确认帧的传输
        join_confirm_frame_t confirm_frame;
        confirm_frame.header.type = FRAME_TYPE_JOIN_CONFIRM;
        confirm_frame.header.source_addr = terminal.address;
        confirm_frame.header.dest_addr = best_relay_response->relay_addr;
        confirm_frame.selected_relay_addr = best_relay_response->relay_addr;
        simulate_network_transmission(&confirm_frame, relays, relay_count, &terminal);

    } else {
        printf("\n没有找到合适的中继节点。入网失败。\n");
    }

    printf("\n========== LoRa多跳网络场景2模拟结束 ==========\n");

    printf("\n========== LoRa多跳网络场景3: AODV路由建立与数据转发模拟开始 ==========\n\n");

    // 模拟终端向一个未知的目的地址发起RREQ
    uint32_t dest_node_addr = 0x30000001; // 假设一个目的节点地址
    printf("--- 步骤6: 终端 [0x%X] 向目的节点 [0x%X] 发起RREQ ---\n", terminal.address, dest_node_addr);
    terminal_send_rreq(&terminal, dest_node_addr);

    // 模拟RREQ帧的传输 (广播)
    rreq_frame_t rreq_to_send;
    rreq_to_send.header.type = FRAME_TYPE_RREQ;
    rreq_to_send.header.source_addr = terminal.address;
    rreq_to_send.header.dest_addr = 0xFFFFFFFF; // 广播
    rreq_to_send.orig_addr = terminal.address;
    rreq_to_send.orig_sequence_num = terminal.current_sequence_num;
    rreq_to_send.dest_addr = dest_node_addr;
    rreq_to_send.dest_sequence_num = 0; // 目的节点序列号未知，设为0
    rreq_to_send.hop_count = 0;
    simulate_network_transmission(&rreq_to_send, relays, relay_count, &terminal);

    // 模拟目的节点（或能到达目的节点的中继）发送RREP
    printf("\n--- 步骤7: 模拟目的节点 [0x%X] 发送RREP ---\n", dest_node_addr);
    rrep_frame_t rrep_to_send;
    rrep_to_send.header.type = FRAME_TYPE_RREP;
    rrep_to_send.header.source_addr = dest_node_addr; // 假设目的节点直接回复
    rrep_to_send.header.dest_addr = terminal.address; // 回复给终端
    rrep_to_send.orig_addr = terminal.address;
    rrep_to_send.dest_addr = dest_node_addr;
    rrep_to_send.orig_sequence_num = terminal.current_sequence_num;
    rrep_to_send.dest_sequence_num = 1; // 假设目的节点序列号为1
    rrep_to_send.hop_count = 1; // 假设目的节点距离中继1跳
    simulate_network_transmission(&rrep_to_send, relays, relay_count, &terminal);

    // 模拟终端发送数据
    printf("\n--- 步骤8: 终端 [0x%X] 向目的节点 [0x%X] 发送数据 ---\n", terminal.address, dest_node_addr);
    uint8_t data_payload[] = "Hello AODV!";
    terminal_send_data(&terminal, dest_node_addr, data_payload, sizeof(data_payload));

    printf("\n========== LoRa多跳网络场景3模拟结束 ==========\n");

    return 0;
}