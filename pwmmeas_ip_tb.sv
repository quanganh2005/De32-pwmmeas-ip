`timescale 1ns / 1ps

import axi_vip_pkg::*;
import design_1_axi_vip_0_0_pkg::*;

module pwmmeas_ip_tb();

    bit aclk    = 0;
    bit aresetn = 0;
    bit pwm_in  = 0;
    wire irq;

    // Dia chi thanh ghi theo Base Address 0xC000_0000
    xil_axi_ulong ADDR_CTRL   = 32'hC000_0000;
    xil_axi_ulong ADDR_STATUS = 32'hC000_0004;
    xil_axi_ulong ADDR_HIGH   = 32'hC000_0008;
    xil_axi_ulong ADDR_LOW    = 32'hC000_000C;
    xil_axi_ulong ADDR_PERIOD = 32'hC000_0010;
    xil_axi_ulong ADDR_MEAS   = 32'hC000_0014;
    xil_axi_ulong ADDR_IP_ID  = 32'hC000_0018;
    xil_axi_ulong ADDR_IRQCLR = 32'hC000_001C;

    xil_axi_prot_t prot = 0;
    xil_axi_resp_t resp;
    bit [31:0] rd_id, rd_high, rd_low, rd_period, rd_status, rd_meas;

    // Xung clock 100 MHz (chu ky 10ns)
    always #5ns aclk = ~aclk;

    design_1_wrapper DUT (
        .aclk_0    (aclk),
        .aresetn_0 (aresetn),
        .pwm_in_0  (pwm_in),
        .irq_0     (irq)
    );

    design_1_axi_vip_0_0_mst_t master_agent;

    // Task phat 1 chu ky xung PWM theo so chu ky clock
    task automatic gen_pwm_cycle(input int high_clks, input int low_clks);
        pwm_in = 1'b1;
        repeat(high_clks) @(posedge aclk);
        pwm_in = 1'b0;
        repeat(low_clks)  @(posedge aclk);
    endtask

    initial begin
        master_agent = new("master vip agent", DUT.design_1_i.axi_vip_0.inst.IF);
        master_agent.set_agent_tag("Master VIP");
        master_agent.set_verbosity(0);
        master_agent.start_master();

        // 1. Nha Reset
        #50ns;
        aresetn = 1;
        #30ns;

        // 2. Kiem tra doc IP_ID (ky vong 0x50573332)
        master_agent.AXI4LITE_READ_BURST(ADDR_IP_ID, prot, rd_id, resp);
        $display("IP_ID      = 0x%08h (Expected: 0x50573332)", rd_id);

        // 3. Bat IP va bat Ngat: CTRL = 0x5 (EN=1, IRQ_EN=1)
        master_agent.AXI4LITE_WRITE_BURST(ADDR_CTRL, prot, 32'h0000_0005, resp);

        // 4. Phat 2 chu ky PWM: High=30 clock (300ns), Low=70 clock (700ns) -> Period=100, Duty=30%
        gen_pwm_cycle(30, 70);
        gen_pwm_cycle(30, 70);
        pwm_in = 1'b1; // Canh len ket thuc chu ky thu 2
        repeat(5) @(posedge aclk);

        // 5. Doc lai cac thanh ghi ket qua
        master_agent.AXI4LITE_READ_BURST(ADDR_HIGH,   prot, rd_high,   resp);
        master_agent.AXI4LITE_READ_BURST(ADDR_LOW,    prot, rd_low,    resp);
        master_agent.AXI4LITE_READ_BURST(ADDR_PERIOD, prot, rd_period, resp);
        master_agent.AXI4LITE_READ_BURST(ADDR_MEAS,   prot, rd_meas,   resp);
        master_agent.AXI4LITE_READ_BURST(ADDR_STATUS, prot, rd_status, resp);

        $display("HIGH_CNT   = %0d (Expected: 30)",  rd_high);
        $display("LOW_CNT    = %0d (Expected: 70)",  rd_low);
        $display("PERIOD_CNT = %0d (Expected: 100)", rd_period);
        $display("MEAS_CNT   = %0d | STATUS = 0x%08h | IRQ = %0b", rd_meas, rd_status, irq);

        if (rd_id == 32'h50573332 && rd_high == 30 && rd_low == 70 && rd_period == 100 && irq == 1)
            $display(">>> TEST PASSED: PWMMEAS_IP MATCHED 100%% <<<");
        else
            $display(">>> TEST FAILED <<<");

        // 6. Test xoa co ngat (ghi 1 vao IRQ_CLR)
        master_agent.AXI4LITE_WRITE_BURST(ADDR_IRQCLR, prot, 32'h0000_0001, resp);
        repeat(5) @(posedge aclk);
        $display("Sau khi xoa IRQ_CLR -> IRQ = %0b (Expected: 0)", irq);

        #50ns;
        $finish;
    end

endmodule