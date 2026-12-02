attribute vec3 a_position;
attribute vec3 a_color;
uniform mat4 u_mvp;
uniform vec3 u_offset;
uniform vec3 u_tint;
varying vec3 v_color;
void main() {
  gl_Position = u_mvp * vec4(a_position + u_offset, 1.0);
  v_color = a_color * u_tint;
}
