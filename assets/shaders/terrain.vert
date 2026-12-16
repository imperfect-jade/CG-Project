attribute vec3 a_position;
attribute vec2 a_uv;
attribute vec3 a_normal;
attribute vec3 a_color;
uniform mat4 u_mvp;
uniform vec3 u_offset;
uniform float u_rotation;
uniform vec3 u_tint;
uniform float u_unlit;
uniform float u_silhouette;
uniform vec3 u_eye;
uniform float u_specular;
varying float v_highlight;
varying vec2 v_uv;
varying vec3 v_color;
void main() {
  float c = cos(u_rotation);
  float s = sin(u_rotation);
  vec3 p = vec3(c * a_position.x + s * a_position.z,
                a_position.y, -s * a_position.x + c * a_position.z);
  vec3 n = vec3(c * a_normal.x + s * a_normal.z,
                a_normal.y, -s * a_normal.x + c * a_normal.z);
  float light = mix(0.50 + 0.50 * max(dot(normalize(n), normalize(vec3(0.4, 0.9, 0.3))), 0.0), 1.0, u_unlit);
  v_color = mix(a_color * light, vec3(1.0), u_silhouette) * u_tint;
  vec3 halfVector = normalize(normalize(vec3(0.4,0.9,0.3)) + normalize(u_eye - (p+u_offset)));
  v_highlight = u_specular * pow(max(dot(normalize(n),halfVector),0.0),16.0);
  v_uv = vec2(c*a_uv.x+s*a_uv.y, -s*a_uv.x+c*a_uv.y) + u_offset.xz;
  gl_Position = u_mvp * vec4(p + u_offset, 1.0);
}
