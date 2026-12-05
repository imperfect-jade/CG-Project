precision mediump float;
uniform sampler2D u_texture;
uniform float u_textured;
uniform float u_opacity;
varying vec2 v_uv;
varying vec3 v_color;
void main() {
  vec3 surface = mix(vec3(1.0), texture2D(u_texture, v_uv).rgb, u_textured);
  gl_FragColor = vec4(surface * v_color, u_opacity);
}
