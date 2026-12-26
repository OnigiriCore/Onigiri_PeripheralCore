`timescale 1ps/1ps
module tb;
    bit clk,rc,arm,flip,reset,strobe;
    wire txa,txb,ea,eb;
    wire [31:0] na,nb,erra,errb,fa,fb;
    duplex u1(clk,rc,arm,txb^flip,txa,ea,na,erra,fa);
    duplex #(.LOCAL_SEED(31'h63a509df),.REMOTE_SEED(31'h13460157))
        u2(clk,rc,arm,txa,txb,eb,nb,errb,fb);
    logic [15:0] data;
    wire [15:0] miss;
    wire [8:0] n;
    wire extra;
    burst_check check0(strobe,reset,data,miss,n,extra);
    bit enable,first,a,x;
    wire y,v,last,fault;
    logic signed [15:0] p,q,bias;
    affine24 calc(clk,reset,enable,first,a,x,p,q,bias,y,v,last,fault);
    logic [23:0] u,w,ref_y;
    logic [15:0] fixture[0:255];
    initial begin
        $readmemh("planes.mem",fixture);
        reset=1; #1; clk=1; rc=1; #1; clk=0; rc=0; reset=0; #1;
        arm=1;
        for(int i=0;i<100000;i++) begin
            flip=(i==515 || i==10947);
            clk=1; #5000; clk=0; #3750; rc=1; #1250; rc=0;
        end
        if(na!=100000 || nb!=na || erra!=2 || errb!=0 || fa!=515 || fb!='1 || !ea || !eb)
            $fatal(1,"duplex n=%d %d errors=%d %d first=%d %d",na,nb,erra,errb,fa,fb);
        arm=0; #1; clk=1; #1; rc=1; #1; clk=0; rc=0;
        if(ea || eb || erra!=0 || errb!=0 || na!=0 || nb!=0) $fatal(1,"release");
        for(int t=0;t<2;t++) begin
            reset=1; #10; reset=0;
            for(int j=0;j<256;j++) begin
                data=fixture[j]^((j==122 && t==1)?16'h0040:16'h0);
                #20000; strobe=1; #20000; strobe=0; #1;
            end
            if(n!=256 || miss!=(t==1?16'h0040:16'h0) || extra) $fatal(1,"burst");
            strobe=1; #1; strobe=0; #1;
            if(!extra) $fatal(1,"extra");
        end
        reset=1; clk=1; #1; clk=0; #1; reset=0; enable=1;
        for(int f=0;f<4096;f++) begin
            u=24'($urandom); w=24'($urandom);
            p=16'($urandom); q=16'($urandom); bias=16'($urandom);
            ref_y=24'(int'(p)*int'(u)+int'(q)*int'(w)+int'(bias));
            for(int k=0;k<24;k++) begin
                first=(k==0); a=u[k]; x=w[k]; #1; clk=1; #1; clk=0;
                if(!v || fault || last!=(k==23) || y!=ref_y[k]) $fatal(1,"affine");
            end
        end
        first=0; #1; clk=1; #1;
        if(!fault || v) $fatal(1,"framing");
        $display("02 burst, 04 affine x4096, 06 duplex x100000 per end with 2 injected errors matched");
        $finish;
    end
endmodule
