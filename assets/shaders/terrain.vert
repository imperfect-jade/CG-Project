attribute vec3 a_position;
attribute vec2 a_uv;
attribute vec3 a_normal;
attribute vec3 a_color;
uniform mat4 u_mvp;
uniform vec3 u_offset;
uniform float u_rotation;
uniform float u_scale;
uniform vec3 u_light_dir;
uniform vec3 u_light_color;
uniform float u_light_intensity;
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
  vec3 local = a_position * u_scale;
  vec3 p = vec3(c * local.x + s * local.z,
                local.y, -s * local.x + c * local.z);
  vec3 n = vec3(c * a_normal.x + s * a_normal.z,
                a_normal.y, -s * a_normal.x + c * a_normal.z);
  vec3 light_dir = normalize(u_light_dir);
  float shade = 0.50 + 0.50 * max(dot(normalize(n), light_dir), 0.0);
  vec3 lighting = mix(vec3(shade) * u_light_color * u_light_intensity, vec3(1.0), u_unlit);
  v_color = mix(a_color * lighting, vec3(1.0), u_silhouette) * u_tint;
  vec3 halfVector = normalize(light_dir + normalize(u_eye - (p+u_offset)));
  v_highlight = u_specular * pow(max(dot(normalize(n),halfVector),0.0),16.0);
  v_uv = vec2(c*a_uv.x+s*a_uv.y, -s*a_uv.x+c*a_uv.y) + u_offset.xz;
  gl_Position = u_mvp * vec4(p + u_offset, 1.0);
}
