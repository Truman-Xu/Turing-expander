N=function() end
function P(b,c) led_color(element[b]:led_index(),1,c>0 and 255 or 0,c==2 and 85 or 0,0) end
for b=8,11 do local x=element[b] x.led_color=N x.led_value=N led_value(x:led_index(),1,255) led_value(x:led_index(),2,0) P(b,0) end
midi_auto_p1=function(s) local e=s:element_index() if s:button_state()>0 and element[15]:button_state()>0 then if e==12 or e==13 then page_load((page_current()+e*2-21)%4) end end return 32+e end
rx_mode(0,3)
self.midirx_cb=function(s,h,d) local p=d[3] if d[1]==15 and d[2]==176 and p>=72 and p<=75 then P(p-64,d[4]) end end
midi_send(15,176,125,1)
