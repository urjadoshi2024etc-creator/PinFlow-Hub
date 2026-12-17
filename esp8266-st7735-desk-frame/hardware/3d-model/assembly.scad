// ESP8266 + 1.8-inch TFT + separate SPI microSD module
// Conceptual 3D placement model. Dimensions are illustrative, not manufacturing CAD.
// Open with OpenSCAD; press F5 for preview or F6 for render.
$fn = 24;

// Layout: NodeMCU left, TFT centre, separate SD breakout right.
module pcb(x,y,w,h,t=1.6,c=[0.05,0.12,0.10]) {
  color(c) translate([x,y,2]) cube([w,h,t]);
}
module pin(x,y,z=3.6) {
  color([0.72,0.74,0.77]) translate([x,y,z]) cylinder(h=7,d=0.65);
}
module header_row(x,y,count,pitch=2.54) {
  for(i=[0:count-1]) pin(x+i*pitch,y);
}
module wire(points, r=0.65, c=[0.9,0.2,0.1]) {
  color(c) for(i=[0:len(points)-2])
    hull() {
      translate(points[i]) sphere(r=r);
      translate(points[i+1]) sphere(r=r);
    }
}
module nodemcu() {
  pcb(0,0,26,58,1.6,[0.035,0.045,0.055]);
  // ESP module shield and antenna end
  color([0.62,0.64,0.66]) translate([5,16,3.7]) cube([16,25,1.2]);
  color([0.08,0.08,0.08]) translate([7,18,5]) cube([12,20,0.6]);
  // USB connector
  color([0.72,0.73,0.75]) translate([8,56,3.5]) cube([10,5,3]);
  header_row(2,4,8); header_row(2,54,8);
}
module tft_module() {
  pcb(47,5,42,52,1.6,[0.72,0.08,0.10]);
  color([0.86,0.87,0.88]) translate([51,10,3.8]) cube([34,42,1]);
  color([0.015,0.02,0.025]) translate([52,11,4.8]) cube([32,40,0.7]);
  // display-side header representation
  for(i=[0:7]) pin(91,12+i*5.5);
  // Integrated SD slot shown only as an unused mechanical feature
  color([0.68,0.69,0.71]) translate([54,5,4]) cube([28,3,1.2]);
}
module sd_module() {
  pcb(112,12,25,38,1.6,[0.02,0.30,0.55]);
  color([0.72,0.73,0.75]) translate([115,15,3.8]) cube([19,23,1.4]);
  header_row(115,14,6,3.5);
}
// Neutral base for presentation
color([0.48,0.32,0.18]) translate([-5,-5,0]) cube([150,72,2]);
nodemcu(); tft_module(); sd_module();

// Colour-coded conceptual jumper routing. Signals correspond to connection-map.svg.
// Shared SPI: SCK=D5 (green), MOSI=D7 (yellow), SD MISO=D6 (orange).
// Independent CS: TFT D2 (blue), SD D8 (violet); TFT DC D1 (pink); TFT RESET D0 (cyan).
wire([[4,5,11],[4,67,13],[93,67,13],[93,48,7]],[0.7],[0.12,0.65,0.28]);
wire([[7,5,11],[7,64,14],[96,64,14],[96,43,7]],[0.7],[0.95,0.78,0.10]);
wire([[10,5,11],[10,61,15],[114,61,15],[114,34,7]],[0.7],[0.95,0.42,0.10]);
wire([[13,5,11],[13,58,16],[90,58,16],[90,43,7]],[0.7],[0.12,0.48,0.90]);
wire([[16,5,11],[16,55,17],[88,55,17],[88,37,7]],[0.7],[0.58,0.30,0.72]);
wire([[19,5,11],[19,52,18],[86,52,18],[86,32,7]],[0.7],[0.92,0.40,0.62]);
wire([[22,5,11],[22,49,19],[112,49,19],[112,28,7]],[0.7],[0.15,0.75,0.82]);
// Ground and 3V3 rails (illustrative)
wire([[2,54,11],[2,69,12],[138,69,12],[138,48,7]],0.8,[0.08,0.08,0.08]);
wire([[24,54,11],[24,72,12],[140,72,12],[140,48,7]],0.8,[0.85,0.12,0.12]);
