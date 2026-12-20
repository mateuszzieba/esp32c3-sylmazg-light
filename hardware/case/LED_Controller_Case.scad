// ESP32-C3 SuperMini + DRV8833 case, all dimensions in mm.
// Render F6; select part and export STL.
// Designed for bare boards and soldered wires, not full-height pin headers.
part = "base_insert"; // [base_insert,base_direct,lid,assembly]
$fn=64;

L=63;
W=38;
base_h=15;
lid_h=3;
wall=2;
floor_h=2.4;
corner=5.5;
boss_r=4;
screw_inset=5.5;
insert_d=4.2; // nominal pilot for M3 heat-set insert ~4.6 OD; adjust to your insert
insert_depth=5.3;
direct_d=2.7;
direct_depth=9;
clearance_d=3.4;
pcb_seat_z=4.6;
esp_l=22.5;
esp_w=18;
drv_l=18.5;
drv_w=16;
esp_x=wall+0.35;
drv_x=30.2;
fit=0.65; // total extra width/length (0.325 mm per side)
locator_t=2;
locator_h=1.5;
end_stop_w=4;
lid_tab_t=2;
lid_tab_h=1.8;
lid_tab_fit=0.4;
usb_width=14;
usb_bottom=pcb_seat_z-0.8;
usb_height=8.4;
wire_slot_w=6;
wire_slot_bottom=8.5;
eps=0.02;

module rounded_rect(l,w,r){
  hull() for(x=[r,l-r], y=[r,w-r]) translate([x,y]) circle(r=r);
}
module rounded_prism(l,w,r,h){
  linear_extrude(height=h) rounded_rect(l,w,r);
}
module pos_screws(){
  for(x=[screw_inset,L-screw_inset], y=[screw_inset,W-screw_inset]) translate([x,y,0]) children();
}
module usb_cut(){
  // Horizontal port centered at y=W/2, sloping roof for easier bridging.
  u=usb_width/2; b=usb_bottom; h=usb_height;
  translate([-eps,W/2,0]) rotate([90,0,90])
    linear_extrude(height=wall+2*eps)
      polygon([[-u,b],[u,b],[u,b+h-2],[u-2,b+h],[-u+2,b+h],[-u,b+h-2]]);
}
module seat(x,len,w,front_open=false){
  // Raised pads below central PCB: no contact with soldered header rows.
  cy=W/2; low=cy-(w+fit)/2; high=cy+(w+fit)/2;
  for(xx=[x+3,x+len-7])
    translate([xx,cy-4,floor_h-eps]) cube([4,8,pcb_seat_z-floor_h+eps]);
  // Reinforced side rails; fit is unchanged, thickness grows OUTWARD.
  for(y=[low-locator_t,high])
    translate([x+4,y,floor_h-eps]) cube([len-8,locator_t,pcb_seat_z-floor_h+locator_h+eps]);
  // Broad end stops; leave the central cable/connector area free.
  if(!front_open) for(y=[cy-6,cy+2])
    translate([x-fit/2-locator_t,y,floor_h-eps]) cube([locator_t,end_stop_w,pcb_seat_z-floor_h+locator_h+eps]);
  for(y=[cy-6,cy+2])
    translate([x+len+fit/2,y,floor_h-eps]) cube([locator_t,end_stop_w,pcb_seat_z-floor_h+locator_h+eps]);
}
module base(insert=true){
 difference(){
  union(){
   difference(){
     rounded_prism(L,W,corner,base_h);
     translate([wall,wall,floor_h]) rounded_prism(L-2*wall,W-2*wall,corner-wall,base_h-floor_h+eps);
   }
   pos_screws() translate([0,0,floor_h-eps]) cylinder(h=base_h-floor_h+eps,r=boss_r);
   seat(esp_x,esp_l,esp_w,true);
   seat(drv_x,drv_l,drv_w,false);
  }
  pos_screws(){
    d=insert?insert_d:direct_d;
    dep=insert?insert_depth:direct_depth;
    if(insert) translate([0,0,base_h-direct_depth]) cylinder(h=direct_depth+eps,d=clearance_d);
    translate([0,0,base_h-dep]) cylinder(h=dep+eps,d=d);
    translate([0,0,base_h-0.65]) cylinder(h=.65+eps,d1=d,d2=d+0.8);
  }
  usb_cut();
  // Cable exits on the opposite end; open-top slot closed by lid.
  translate([L-wall-eps,W/2-wire_slot_w/2,wire_slot_bottom]) cube([wall+2*eps,wire_slot_w,base_h-wire_slot_bottom+eps]);
  // Two floor holes for a miniature cable tie and a relief for the tie underneath.
  for(y=[W/2-5,W/2+5])
    translate([L-4.1-1.2,y-0.95,-eps]) cube([2.4,1.9,floor_h+2*eps]);
  translate([L-4.1-1.5,W/2-6,-eps]) cube([3,12,0.9+eps]);
 }
}
module slot(l,w,h){
 hull() for(x=[-(l-w)/2,(l-w)/2]) translate([x,0,0]) cylinder(h=h,d=w);
}
// Lid modeled in installed orientation; export flipped to sit outer face on bed.
module lid_installed(){
 difference(){
  union(){
   translate([0,0,base_h]) rounded_prism(L,W,corner,lid_h);
   // four locating tabs on inside edges, well away from screw bosses and cables.
   for(x=[14,43],y=[wall+lid_tab_fit,W-wall-lid_tab_fit-lid_tab_t])
     translate([x,y,base_h-lid_tab_h]) cube([8,lid_tab_t,lid_tab_h+eps]);
  }
  pos_screws(){
   translate([0,0,base_h-eps]) cylinder(d=clearance_d,h=lid_h+2*eps);
   // recess for M3 button/pan heads up to 6.2 mm diameter
   translate([0,0,base_h+lid_h-1.25]) cylinder(d=6.4,h=1.25+eps);
  }
  // Vent slots over driver and center; 2mm openings print without support.
  for(x=[35,39.3,43.6,47.9,52.2])
    translate([x,W/2,base_h-eps]) rotate([0,0,90]) slot(13,2.1,lid_h+2*eps);
 }
}
module lid_print(){
 translate([0,W,base_h+lid_h]) rotate([180,0,0]) lid_installed();
}
module mock_pcb(x,l,w,c){
 color(c) translate([x,(W-w)/2,pcb_seat_z]) cube([l,w,1.2]);
}
if(part=="base_insert") base(true);
else if(part=="base_direct") base(false);
else if(part=="lid") lid_print();
else if(part=="assembly"){
 color([0.19,0.22,0.26]) base(true);
 mock_pcb(esp_x,esp_l,esp_w,[0.06,0.08,0.1]);
 mock_pcb(drv_x,drv_l,drv_w,[0.34,0.19,0.53]);
 color([.72,.76,.8,.42]) lid_installed();
}
