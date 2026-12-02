attribute vec3 a_position;
attribute vec3 a_color;
uniform mat4 u_mvp;
uniform vec3 u_offset;
uniform vec3 u_tint;
uniform float u_rotation;
varying vec3 v_color;
void main() {
  float c = cos(u_rotation);
  float s = sin(u_rotation);
  vec3 rotated = vec3(c * a_position.x + s * a_position.z,
                      a_position.y,
                      -s * a_position.x + c * a_position.z);
  gl_Position = u_mvp * vec4(rotated + u_offset, 1.0);
  v_color = a_color * u_tint;
}
