R=module_rotation()
function V(e) local r,c=e//4,e%4 for _=1,R do r,c=c,3-r end return r*4+c end
N=function() end S={} E={}
function U(v) local x=element[E[v]] local s=S[v] local w=s==1 and 26 or 0 led_color(x:led_index(),1,s==127 and 64+x:potmeter_value()*3//2 or w,w,w) end
function C() for e=0,15 do local x=element[e] x.led_color=N x.led_value=N led_value(x:led_index(),1,255) U(V(e)) end end
for e=0,15 do E[V(e)]=e end C()
midi_auto_ch=function(s) return 0 end
midi_auto_cmd=function(s) return 176 end
midi_auto_p1=function(s) local v=V(s:element_index()) U(v) return 32+v end
rx_mode(0,3)
self.midirx_cb=function(s,h,d)
local p,v=d[3],d[4]
if d[1]~=15 or d[2]~=176 then
elseif p<16 then S[p]=v U(p)
elseif p==127 then C() for e=0,15 do midi_send(0,176,32+V(e),element[e]:potmeter_value()) end end
end
midi_send(15,176,125,1)
