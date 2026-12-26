`timescale 1ps/1ps
// Single-clock-domain interfaces. arm is synchronous to each named clock and
// must bracket complete bursts. RX phase, I/O cells and pin constraints are external.
module duplex #(
    parameter logic [30:0] LOCAL_SEED=31'h13460157,
    parameter logic [30:0] REMOTE_SEED=31'h63a509df
)(
    input logic tx_clk,rx_clk,arm,rx_bit,
    output logic tx_bit,tx_oe,
    output logic [31:0] observed, errors, first_error);
    logic [30:0] send_state,expect_state;
    function automatic logic [30:0] step(input logic [30:0] s);
        step = {s[29:0],s[30]^s[27]};
    endfunction
    always_ff @(posedge tx_clk) begin
        tx_oe<=arm;
        if(!arm) begin send_state<=LOCAL_SEED; tx_bit<=0; end
        else begin tx_bit<=send_state[30]; send_state<=step(send_state); end
    end
    always_ff @(posedge rx_clk) begin
        if(!arm) begin
            observed<=0; errors<=0; first_error<='1; expect_state<=REMOTE_SEED;
        end else if(!(&observed)) begin
            observed<=observed+1;
            expect_state<=step(expect_state);
            if(rx_bit!=expect_state[30]) begin
                if(errors==0) first_error<=observed;
                errors<=errors+1;
            end
        end
    end
endmodule

// Compare one 256-symbol burst with the pinbus/data.h test words.
module burst_check #(parameter logic [15:0] MASK=16'hffff)(
    input logic strobe,reset,input logic [15:0] data,
    output logic [15:0] mismatch,output logic [8:0] count,output logic extra);
    function automatic logic [15:0] word(input int lane,input int n);
        word = n==0 ? 16'(1<<lane) : 16'((lane*4051+1)^((n*(2*lane+1))*257));
    endfunction
    logic [15:0] expected;
    always_comb begin
        for(int i=0;i<16;i++) expected[i]=1'(word(i,int'(count[7:4]))>>(15-count[3:0]));
    end
    always_ff @(posedge strobe or posedge reset) begin
        if(reset) begin mismatch<=0; count<=0; extra<=0; end
        else if(count<256) begin
            count<=count+1;
            mismatch<=mismatch|((expected^data)&MASK);
        end else extra<=1;
    end
endmodule

// LSB-first integer arithmetic. Coefficients fixed for each frame.
// New frame accepted only when idle. end of word is explicit at bit 23.
module affine24(input logic clk,reset,valid,start,a,x,
    input logic signed [15:0] p,q,bias,
    output logic y,out_valid,last,fault);
    logic signed [18:0] carry,pa,qx,z;
    logic [4:0] left;
    function automatic logic signed [18:0] ext(input logic signed [15:0] v);
        ext = {{3{v[15]}},v};
    endfunction
    always_comb z=(start?ext(bias):carry)+(a?(start?ext(p):pa):19'sd0)
                     +(x?(start?ext(q):qx):19'sd0);
    always_ff @(posedge clk) begin
        out_valid<=0; last<=0;
        if(reset) begin left<=0; fault<=0; carry<=0; y<=0; pa<=0; qx<=0; end
        else if(valid && !fault) begin
            if(start!=(left==0)) fault<=1;
            else begin
                if(start) begin pa<=ext(p); qx<=ext(q); end
                left<=start?5'd23:left-1;
                carry<=z>>>1; y<=z[0]; out_valid<=1; last<=(left==1);
            end
        end
    end
endmodule
