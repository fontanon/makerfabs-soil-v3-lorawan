function decodeUplink(input) {
  var b = input.bytes;
  if (input.fPort !== 1 || b.length !== 9) return {errors:["Expected 9 bytes on port 1"]};
  function u16(i) { return b[i] | (b[i+1] << 8); }
  var t = u16(3), h = u16(5);
  var data = {soil_moisture: b[0], soil_adc: u16(1), battery_voltage: u16(7)/1000};
  if (t !== 32768) data.temperature = (t >= 32768 ? t - 65536 : t)/100;
  if (h !== 65535) data.humidity = h/100;
  return {data:data};
}
