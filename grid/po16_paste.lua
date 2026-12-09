B=element[0] and 0 or 1 R=module_rotation() L=2
function X(e) return element[e+B] end
function V(e) local r,c=e//4,e%4 for _=1,R do r,c=c,3-r end return r*4+c end
N=function() end
function C() for e=0,15 do local x=X(e) x.led_color=N x.led_value=N local l=x:led_index() led_color(l,1,0,0,0) led_color(l,L,255,0,0) end end
E={} for e=0,15 do E[V(e)]=e led_value(X(e):led_index(),L,0) end C()
midi_auto_ch=function(s) return 0 end
midi_auto_cmd=function(s) return 176 end
midi_auto_p1=function(s) return 32+V(s:element_index()) end
rx_mode(0,3)
self.midirx_cb=function(s,h,d)
if d[1]~=15 or d[2]~=176 then return end
local p,v=d[3],d[4]
if p<16 then led_value(X(E[p]):led_index(),L,v>0 and 255 or 0)
elseif p==127 then C() for e=0,15 do midi_send(0,176,32+V(e),X(e):potmeter_value()) end
elseif p==126 then midi_send(15,176,126,B*8+R) end
end
midi_send(15,176,125,1)
