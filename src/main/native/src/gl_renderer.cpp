#include "gl_platform.h"
#include "gl_renderer.h"
#include <iostream>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <unordered_map>
#include <utility>

// OpenGL function pointer types
typedef void (GL_API* GL_GENVERTEXARRAYS)(int, uint32_t*);
typedef void (GL_API* GL_DELETEVERTEXARRAYS)(int, const uint32_t*);
typedef void (GL_API* GL_BINDVERTEXARRAY)(uint32_t);
typedef void (GL_API* GL_GENBUFFERS)(int, uint32_t*);
typedef void (GL_API* GL_DELETEBUFFERS)(int, const uint32_t*);
typedef void (GL_API* GL_BINDBUFFER)(uint32_t, uint32_t);
typedef void (GL_API* GL_BUFFERDATA)(uint32_t, intptr_t, const void*, uint32_t);
typedef void (GL_API* GL_ENABLEVERTEXATTRIBARRAY)(uint32_t);
typedef void (GL_API* GL_VERTEXATTRIBPOINTER)(uint32_t, int, uint32_t, int, int, const void*);
typedef uint32_t (GL_API* GL_CREATESHADER)(uint32_t);
typedef void (GL_API* GL_SHADERSOURCE)(uint32_t, int, const char**, const int*);
typedef void (GL_API* GL_COMPILESHADER)(uint32_t);
typedef void (GL_API* GL_GETSHADERIV)(uint32_t, uint32_t, int*);
typedef void (GL_API* GL_GETSHADERINFOLOG)(uint32_t, int, int*, char*);
typedef uint32_t (GL_API* GL_CREATEPROGRAM)(void);
typedef void (GL_API* GL_ATTACHSHADER)(uint32_t, uint32_t);
typedef void (GL_API* GL_BINDATTRIBLOCATION)(uint32_t, uint32_t, const char*);
typedef void (GL_API* GL_LINKPROGRAM)(uint32_t);
typedef void (GL_API* GL_GETPROGRAMIV)(uint32_t, uint32_t, int*);
typedef void (GL_API* GL_GETPROGRAMINFOLOG)(uint32_t, int, int*, char*);
typedef void (GL_API* GL_DELETESHADER)(uint32_t);
typedef void (GL_API* GL_USEPROGRAM)(uint32_t);
typedef void (GL_API* GL_UNIFORMMATRIX4FV)(int, int, int, const float*);
typedef int (GL_API* GL_GETUNIFORMLOCATION)(uint32_t, const char*);
typedef void (GL_API* GL_UNIFORM1I)(int, int);
typedef void (GL_API* GL_UNIFORM1F)(int, float);
typedef void (GL_API* GL_UNIFORM3FV)(int, int, const float*);
typedef void (GL_API* GL_UNIFORM4FV)(int, int, const float*);
typedef void (GL_API* GL_VIEWPORT)(int, int, int, int);
typedef void (GL_API* GL_ENABLE)(uint32_t);
typedef void (GL_API* GL_DISABLE)(uint32_t);
typedef void (GL_API* GL_DEPTHFUNC)(uint32_t);
typedef void (GL_API* GL_BLENDFUNC)(uint32_t, uint32_t);
typedef void (GL_API* GL_DRAWELEMENTS)(uint32_t, int, uint32_t, const void*);
typedef void (GL_API* GL_ACTIVETEXTURE)(uint32_t);
typedef void (GL_API* GL_BINDTEXTURE)(uint32_t, uint32_t);
typedef void (GL_API* GL_GENTEXTURES)(int, uint32_t*);
typedef void (GL_API* GL_DELETETEXTURES)(int, const uint32_t*);
typedef void (GL_API* GL_TEXIMAGE2D)(uint32_t, int, int, int, int, int, uint32_t, uint32_t, const void*);
typedef void (GL_API* GL_TEXPARAMETERI)(uint32_t, uint32_t, int);
typedef void (GL_API* GL_GENERATEMIPMAP)(uint32_t);
typedef void (GL_API* GL_GETINTEGERV)(uint32_t, int*);
typedef uint32_t (GL_API* GL_GETERROR)(void);
typedef void (GL_API* GL_GETBOOLEANV)(uint32_t, uint8_t*);
typedef void (GL_API* GL_GETTEXIMAGE)(uint32_t, int, uint32_t, uint32_t, void*);
typedef void (GL_API* GL_GETTEXLEVELPARAMETERIV)(uint32_t, int, uint32_t, int*);
typedef void (GL_API* GL_GENQUERIES)(int, uint32_t*);
typedef void (GL_API* GL_BEGINQUERY)(uint32_t, uint32_t);
typedef void (GL_API* GL_ENDQUERY)(uint32_t);
typedef void (GL_API* GL_GETQUERYOBJECTUI64V)(uint32_t, uint32_t, uint64_t*);
typedef void (GL_API* GL_DELETEQUERIES)(int, const uint32_t*);

// Global function pointers (loaded once during initialize)
static GL_GENVERTEXARRAYS     glGenVertexArrays = nullptr;
static GL_DELETEVERTEXARRAYS  glDeleteVertexArrays = nullptr;
static GL_BINDVERTEXARRAY     glBindVertexArray = nullptr;
static GL_GENBUFFERS          glGenBuffers = nullptr;
static GL_DELETEBUFFERS       glDeleteBuffers = nullptr;
static GL_BINDBUFFER          glBindBuffer = nullptr;
static GL_BUFFERDATA          glBufferData = nullptr;
static GL_ENABLEVERTEXATTRIBARRAY glEnableVertexAttribArray = nullptr;
static GL_VERTEXATTRIBPOINTER glVertexAttribPointer = nullptr;
static GL_CREATESHADER        glCreateShader = nullptr;
static GL_SHADERSOURCE        glShaderSource = nullptr;
static GL_COMPILESHADER       glCompileShader = nullptr;
static GL_GETSHADERIV         glGetShaderiv = nullptr;
static GL_GETSHADERINFOLOG    glGetShaderInfoLog = nullptr;
static GL_CREATEPROGRAM       glCreateProgram = nullptr;
static GL_ATTACHSHADER        glAttachShader = nullptr;
static GL_BINDATTRIBLOCATION  glBindAttribLocation = nullptr;
static GL_LINKPROGRAM         glLinkProgram = nullptr;
static GL_GETPROGRAMIV        glGetProgramiv = nullptr;
static GL_GETPROGRAMINFOLOG   glGetProgramInfoLog = nullptr;
static GL_DELETESHADER        glDeleteShader = nullptr;
static GL_USEPROGRAM          glUseProgram = nullptr;
static GL_UNIFORMMATRIX4FV    glUniformMatrix4fv = nullptr;
static GL_GETUNIFORMLOCATION  glGetUniformLocation = nullptr;
static GL_UNIFORM1I           glUniform1i = nullptr;
static GL_UNIFORM1F           glUniform1f = nullptr;
static GL_UNIFORM3FV          glUniform3fv = nullptr;
static GL_UNIFORM4FV          glUniform4fv = nullptr;
static GL_VIEWPORT            glViewport = nullptr;
static GL_ENABLE              glEnable = nullptr;
static GL_DISABLE             glDisable = nullptr;
static GL_DEPTHFUNC           glDepthFunc = nullptr;
static GL_BLENDFUNC           glBlendFunc = nullptr;
static GL_DRAWELEMENTS        glDrawElements = nullptr;
static GL_ACTIVETEXTURE       glActiveTexture = nullptr;
static GL_BINDTEXTURE         glBindTexture = nullptr;
static GL_GENTEXTURES         glGenTextures = nullptr;
static GL_DELETETEXTURES      glDeleteTextures = nullptr;
static GL_TEXIMAGE2D          glTexImage2D = nullptr;
typedef void (GL_API* GL_COMPRESSEDTEXIMAGE2D)(uint32_t target, int level, uint32_t internalformat,
                                               int width, int height, int border,
                                               int imageSize, const void* data);
static GL_COMPRESSEDTEXIMAGE2D glCompressedTexImage2D = nullptr;
// Set once a level-0 compressed upload raises a GL error: the driver has no
// S3TC, so every later sheet skips straight to the RGBA fallback.
static bool s_s3tcDisabled = false;
static GL_TEXPARAMETERI       glTexParameteri = nullptr;
static GL_GENERATEMIPMAP      glGenerateMipmap = nullptr;
static GL_GETINTEGERV         glGetIntegerv = nullptr;
static GL_GETERROR            glGetError = nullptr;
typedef int (GL_API* GL_ISENABLED)(uint32_t);
static GL_ISENABLED           glIsEnabled = nullptr;
static GL_GETBOOLEANV         glGetBooleanv = nullptr;
static GL_GETTEXIMAGE         glGetTexImage = nullptr;
static GL_GETTEXLEVELPARAMETERIV glGetTexLevelParameteriv = nullptr;
static GL_GENQUERIES          glGenQueries = nullptr;
static GL_BEGINQUERY          glBeginQuery = nullptr;
static GL_ENDQUERY            glEndQuery = nullptr;
static GL_GETQUERYOBJECTUI64V glGetQueryObjectui64v = nullptr;
static GL_DELETEQUERIES       glDeleteQueries = nullptr;

// Append one line to the shared runtime diagnostic report (same file the
// native_bridge report uses; append mode keeps sections together).
static void appendDiagLine(const std::string& s) {
    if (const char* tmp = std::getenv("TEMP")) {
        std::ofstream f(std::string(tmp) + "\\opencode\\native_tex_report.txt",
                        std::ios::app);
        if (f) f << s << '\n';
    }
}

#define LOAD_GL_FUNC(name, var) \
    do { \
        const char* funcName = #name; \
        var = reinterpret_cast<decltype(var)>(glPlatformLoadProc(funcName)); \
        if (!var) { \
            std::cerr << "[GL] Failed to load " << funcName << std::endl; \
            return false; \
        } \
    } while(0)

// OpenGL constants
constexpr uint32_t GL_ARRAY_BUFFER = 0x8892;
constexpr uint32_t GL_ELEMENT_ARRAY_BUFFER = 0x8893;
// S3TC / DXT (GL_EXT_texture_compression_s3tc); 0x83F1 is the RGBA DXT1
// variant so 1-bit-alpha VTF DXT1 blocks keep their punch-through.
constexpr uint32_t GL_COMPRESSED_RGBA_S3TC_DXT1_EXT = 0x83F1;
constexpr uint32_t GL_COMPRESSED_RGBA_S3TC_DXT3_EXT = 0x83F2;
constexpr uint32_t GL_COMPRESSED_RGBA_S3TC_DXT5_EXT = 0x83F3;
constexpr uint32_t GL_STATIC_DRAW = 0x88E4;
constexpr uint32_t GL_FALSE = 0;
constexpr uint32_t GL_FLOAT = 0x1406;
constexpr uint32_t GL_UNSIGNED_INT = 0x1405;
constexpr uint32_t GL_TRIANGLES = 0x0004;
constexpr uint32_t GL_VERTEX_SHADER = 0x8B31;
constexpr uint32_t GL_FRAGMENT_SHADER = 0x8B30;
constexpr uint32_t GL_COMPILE_STATUS = 0x8B81;
constexpr uint32_t GL_LINK_STATUS = 0x8B82;
constexpr uint32_t GL_INFO_LOG_LENGTH = 0x8B84;
constexpr uint32_t GL_TEXTURE0 = 0x84C0;
constexpr uint32_t GL_TEXTURE_2D = 0x0DE1;
constexpr uint32_t GL_RGBA8 = 0x8058;
constexpr uint32_t GL_RGBA = 0x1908;
constexpr uint32_t GL_UNSIGNED_BYTE = 0x1401;
constexpr uint32_t GL_TEXTURE_MIN_FILTER = 0x2801;
constexpr uint32_t GL_TEXTURE_MAG_FILTER = 0x2800;
constexpr uint32_t GL_TEXTURE_BASE_LEVEL = 0x813C;
constexpr uint32_t GL_TEXTURE_MAX_LEVEL = 0x813D;
constexpr uint32_t GL_LINEAR = 0x2601;
constexpr uint32_t GL_LINEAR_MIPMAP_LINEAR = 0x2703;
constexpr uint32_t GL_GENERATE_MIPMAP = 0x8191;
constexpr uint32_t GL_DEPTH_TEST = 0x0B71;
constexpr uint32_t GL_CULL_FACE = 0x0B44;
constexpr uint32_t GL_DEPTH_WRITEMASK = 0x0B72;
constexpr uint32_t GL_TEXTURE_WIDTH = 0x1000;
constexpr uint32_t GL_TEXTURE_HEIGHT = 0x1001;
constexpr uint32_t GL_SAMPLES_PASSED = 0x8914;
constexpr uint32_t GL_QUERY_RESULT = 0x8866;
constexpr uint32_t GL_LEQUAL = 0x0203;
constexpr uint32_t GL_BLEND = 0x0BE2;
constexpr uint32_t GL_SRC_ALPHA = 0x0302;
constexpr uint32_t GL_ONE_MINUS_SRC_ALPHA = 0x0303;
constexpr int GL_CURRENT_PROGRAM = 0x8B8D;
constexpr int GL_ACTIVE_TEXTURE = 0x84E0;
constexpr int GL_TEXTURE_BINDING_2D = 0x8069;

// Missing constants used in renderMesh state save/restore
constexpr uint32_t GL_DEPTH_FUNC = 0x0B74; // was 0x0B66 (invalid) -> glDepthFunc(prev) produced GL_INVALID_ENUM every frame
constexpr uint32_t GL_BLEND_SRC = 0x0BE1;
constexpr uint32_t GL_BLEND_DST = 0x0BE0;

typedef unsigned int GLenum;

const char* GlRenderer::VERTEX_SHADER_SOURCE = R"(
#version 150 core
in vec3 in_position;
in vec3 in_normal;
in vec2 in_texcoord;

uniform mat4 u_modelViewProjection;
uniform mat4 u_modelMatrix;

out vec2 v_texcoord;
out vec3 v_normal;
out vec3 v_worldPos;

void main() {
    v_texcoord = in_texcoord;
    v_normal = mat3(u_modelViewProjection) * in_normal;
    v_worldPos = (u_modelMatrix * vec4(in_position, 1.0)).xyz;
    gl_Position = u_modelViewProjection * vec4(in_position, 1.0);
}
)";

const char* GlRenderer::FRAGMENT_SHADER_SOURCE = R"(
#version 150 core
in vec2 v_texcoord;
in vec3 v_normal;

uniform sampler2D u_texture;
uniform vec3 u_lightDir;
uniform float u_ambient;
uniform vec4 u_colorTint;

out vec4 fragColor;

void main() {
    vec4 texColor = texture(u_texture, v_texcoord);
    float NdotL = max(dot(normalize(v_normal), normalize(u_lightDir)), 0.0);
    float lighting = u_ambient + (1.0 - u_ambient) * NdotL;
    fragColor = vec4(texColor.rgb * u_colorTint.rgb * lighting, texColor.a * u_colorTint.a);
}
)";

const char* GlRenderer::FRAGMENT_SHADER_UNLIT = R"(
#version 150 core
in vec2 v_texcoord;

uniform sampler2D u_texture;
uniform vec4 u_colorTint;

out vec4 fragColor;

void main() {
    vec4 texColor = texture(u_texture, v_texcoord);
    fragColor = vec4(texColor.rgb * u_colorTint.rgb, texColor.a * u_colorTint.a);
}
)";

const char* GlRenderer::FRAGMENT_SHADER_EYE = R"(
#version 150 core
in vec2 v_texcoord;
in vec3 v_normal;
in vec3 v_worldPos;

uniform sampler2D u_texture;
uniform vec3 u_lightDir;
uniform vec3 u_cameraPos;
uniform float u_ambient;
uniform float u_phongBoost;
uniform vec4 u_colorTint;

out vec4 fragColor;

void main() {
    vec4 texColor = texture(u_texture, v_texcoord);
    vec3 N = normalize(v_normal);
    vec3 L = normalize(u_lightDir);
    float NdotL = max(dot(N, L), 0.0);
    float lighting = u_ambient + (1.0 - u_ambient) * NdotL;
    vec3 V = normalize(u_cameraPos - v_worldPos);
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 32.0) * u_phongBoost;
    vec3 color = texColor.rgb * u_colorTint.rgb * lighting + vec3(spec);
    fragColor = vec4(color, texColor.a * u_colorTint.a);
}
)";

uint32_t GlRenderer::s_programBase = 0;
uint32_t GlRenderer::s_programUnlit = 0;
uint32_t GlRenderer::s_programEye = 0;
bool GlRenderer::s_initialized = false;
float GlRenderer::s_cameraPos[3] = {0.0f, 0.0f, 0.0f};
float GlRenderer::s_phongBoost = 0.3f;
// Identity view-projection so renderMesh stays well-defined before the Java
// side supplies a real matrix each frame.
float GlRenderer::s_viewProjection[16] = {
    1, 0, 0, 0,
    0, 1, 0, 0,
    0, 0, 1, 0,
    0, 0, 0, 1,
};
static std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> s_meshBuffers;

// Column-major 4x4 multiplication: out = a * b
static void matMul4(const float* a, const float* b, float* out) {
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 4; row++) {
            float sum = 0.0f;
            for (int k = 0; k < 4; k++) {
                sum += a[k * 4 + row] * b[col * 4 + k];
            }
            out[col * 4 + row] = sum;
        }
    }
}

bool GlRenderer::initialize() {
    if (s_initialized) return true;

    if (!glPlatformLoadProc("glGetString")) {
        std::cerr << "[GL] OpenGL library not available" << std::endl;
        return false;
    }

    LOAD_GL_FUNC(glGenVertexArrays, glGenVertexArrays);
    LOAD_GL_FUNC(glDeleteVertexArrays, glDeleteVertexArrays);
    LOAD_GL_FUNC(glBindVertexArray, glBindVertexArray);
    LOAD_GL_FUNC(glGenBuffers, glGenBuffers);
    LOAD_GL_FUNC(glDeleteBuffers, glDeleteBuffers);
    LOAD_GL_FUNC(glBindBuffer, glBindBuffer);
    LOAD_GL_FUNC(glBufferData, glBufferData);
    LOAD_GL_FUNC(glEnableVertexAttribArray, glEnableVertexAttribArray);
    LOAD_GL_FUNC(glVertexAttribPointer, glVertexAttribPointer);
    LOAD_GL_FUNC(glCreateShader, glCreateShader);
    LOAD_GL_FUNC(glShaderSource, glShaderSource);
    LOAD_GL_FUNC(glCompileShader, glCompileShader);
    LOAD_GL_FUNC(glGetShaderiv, glGetShaderiv);
    LOAD_GL_FUNC(glGetShaderInfoLog, glGetShaderInfoLog);
    LOAD_GL_FUNC(glCreateProgram, glCreateProgram);
    LOAD_GL_FUNC(glAttachShader, glAttachShader);
    LOAD_GL_FUNC(glBindAttribLocation, glBindAttribLocation);
    LOAD_GL_FUNC(glLinkProgram, glLinkProgram);
    LOAD_GL_FUNC(glGetProgramiv, glGetProgramiv);
    LOAD_GL_FUNC(glGetProgramInfoLog, glGetProgramInfoLog);
    LOAD_GL_FUNC(glDeleteShader, glDeleteShader);
    LOAD_GL_FUNC(glUseProgram, glUseProgram);
    LOAD_GL_FUNC(glUniformMatrix4fv, glUniformMatrix4fv);
    LOAD_GL_FUNC(glGetUniformLocation, glGetUniformLocation);
    LOAD_GL_FUNC(glUniform1i, glUniform1i);
    LOAD_GL_FUNC(glUniform1f, glUniform1f);
    LOAD_GL_FUNC(glUniform3fv, glUniform3fv);
    LOAD_GL_FUNC(glUniform4fv, glUniform4fv);
    LOAD_GL_FUNC(glEnable, glEnable);
    LOAD_GL_FUNC(glDisable, glDisable);
    LOAD_GL_FUNC(glDepthFunc, glDepthFunc);
    LOAD_GL_FUNC(glBlendFunc, glBlendFunc);
    LOAD_GL_FUNC(glDrawElements, glDrawElements);
    LOAD_GL_FUNC(glActiveTexture, glActiveTexture);
    LOAD_GL_FUNC(glBindTexture, glBindTexture);
    LOAD_GL_FUNC(glGenTextures, glGenTextures);
    LOAD_GL_FUNC(glDeleteTextures, glDeleteTextures);
    LOAD_GL_FUNC(glTexImage2D, glTexImage2D);
    // Non-fatal (GL 1.3 entry point): when absent, uploadCompressedTexture()
    // returns 0 and callers fall back to the RGBA decode+upload path.
    glCompressedTexImage2D = reinterpret_cast<GL_COMPRESSEDTEXIMAGE2D>(
        glPlatformLoadProc("glCompressedTexImage2D"));
    LOAD_GL_FUNC(glTexParameteri, glTexParameteri);
    LOAD_GL_FUNC(glGenerateMipmap, glGenerateMipmap);
    LOAD_GL_FUNC(glGetIntegerv, glGetIntegerv);
    LOAD_GL_FUNC(glGetError, glGetError);
    LOAD_GL_FUNC(glIsEnabled, glIsEnabled);
    // Optional diagnostics entry points (non-fatal: dump* helpers null-check).
    glGetBooleanv = reinterpret_cast<GL_GETBOOLEANV>(
        glPlatformLoadProc("glGetBooleanv"));
    glGetTexImage = reinterpret_cast<GL_GETTEXIMAGE>(
        glPlatformLoadProc("glGetTexImage"));
    glGetTexLevelParameteriv = reinterpret_cast<GL_GETTEXLEVELPARAMETERIV>(
        glPlatformLoadProc("glGetTexLevelParameteriv"));
    // Occlusion-query probes for the first draws (diagnostics, non-fatal).
    glGenQueries = reinterpret_cast<GL_GENQUERIES>(glPlatformLoadProc("glGenQueries"));
    glBeginQuery = reinterpret_cast<GL_BEGINQUERY>(glPlatformLoadProc("glBeginQuery"));
    glEndQuery = reinterpret_cast<GL_ENDQUERY>(glPlatformLoadProc("glEndQuery"));
    glGetQueryObjectui64v = reinterpret_cast<GL_GETQUERYOBJECTUI64V>(
        glPlatformLoadProc("glGetQueryObjectui64v"));
    glDeleteQueries = reinterpret_cast<GL_DELETEQUERIES>(
        glPlatformLoadProc("glDeleteQueries"));

    // Compile and link shader programs
    uint32_t vs = compileShader(GL_VERTEX_SHADER, VERTEX_SHADER_SOURCE);
    if (!vs) return false;

    auto linkWithVs = [vs](const char* fsSource, const char* name) {
        uint32_t fs = GlRenderer::compileShader(GL_FRAGMENT_SHADER, fsSource);
        if (!fs) return static_cast<uint32_t>(0);
        uint32_t program = GlRenderer::linkProgram(vs, fs);
        glDeleteShader(fs);
        if (!program) std::cerr << "[GL] Failed to link " << name << " program" << std::endl;
        return program;
    };

    s_programBase = linkWithVs(FRAGMENT_SHADER_SOURCE, "base");
    s_programUnlit = linkWithVs(FRAGMENT_SHADER_UNLIT, "unlit");
    s_programEye = linkWithVs(FRAGMENT_SHADER_EYE, "eye");
    glDeleteShader(vs);

    if (!s_programBase) return false;

    s_initialized = true;
    std::cout << "[GL] Renderer initialized, programs: base=" << s_programBase
              << " unlit=" << s_programUnlit << " eye=" << s_programEye << std::endl;
    return true;
}

uint32_t GlRenderer::compileShader(uint32_t type, const char* source) {
    uint32_t shader = glCreateShader(type);
    if (!shader) return 0;

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        int logLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
        if (logLen > 0) {
            std::vector<char> log(logLen);
            glGetShaderInfoLog(shader, logLen, nullptr, log.data());
            std::cerr << "[GL] Shader compile error: " << log.data() << std::endl;
        }
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

uint32_t GlRenderer::linkProgram(uint32_t vs, uint32_t fs) {
    uint32_t program = glCreateProgram();
    if (!program) return 0;

    glAttachShader(program, vs);
    glAttachShader(program, fs);

    // Bind attribute locations
    // These must match the VAO vertex attribute setup in buildMesh
    // in_position = 0, in_normal = 1, in_texcoord = 2
    glBindAttribLocation(program, 0, "in_position");
    glBindAttribLocation(program, 1, "in_normal");
    glBindAttribLocation(program, 2, "in_texcoord");

    glLinkProgram(program);

    int linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        int logLen = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLen);
        if (logLen > 0) {
            std::vector<char> log(logLen);
            glGetProgramInfoLog(program, logLen, nullptr, log.data());
            std::cerr << "[GL] Program link error: " << log.data() << std::endl;
        }
        glDeleteShader(program);
        return 0;
    }

    return program;
}

uint32_t GlRenderer::buildMesh(const std::vector<MeshVertex>& vertices, const std::vector<uint32_t>& indices) {
    if (vertices.empty() || indices.empty()) return 0;

    uint32_t vao = 0;
    uint32_t vbo = 0;
    uint32_t ebo = 0;

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    // VBO: interleaved vertex data (8 floats = 32 bytes per vertex)
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER,
        static_cast<intptr_t>(vertices.size() * sizeof(MeshVertex)),
        vertices.data(), GL_STATIC_DRAW);

    // Position (location 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
        reinterpret_cast<const void*>(offsetof(MeshVertex, x)));
    glEnableVertexAttribArray(0);

    // Normal (location 1)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
        reinterpret_cast<const void*>(offsetof(MeshVertex, nx)));
    glEnableVertexAttribArray(1);

    // Texcoord (location 2)
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
        reinterpret_cast<const void*>(offsetof(MeshVertex, u)));
    glEnableVertexAttribArray(2);

    // EBO
    glGenBuffers(1, &ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
        static_cast<intptr_t>(indices.size() * sizeof(uint32_t)),
        indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);

    s_meshBuffers[vao] = {vbo, ebo};

    std::cout << "[GL] Built mesh vao=" << vao << " vbo=" << vbo
              << " ebo=" << ebo << " verts=" << vertices.size()
              << " indices=" << indices.size() << std::endl;

    return vao;
}

void GlRenderer::destroyMesh(uint32_t vao) {
    if (!vao) return;
    auto it = s_meshBuffers.find(vao);
    if (it != s_meshBuffers.end()) {
        if (it->second.first && glDeleteBuffers) glDeleteBuffers(1, &it->second.first);
        if (it->second.second && glDeleteBuffers) glDeleteBuffers(1, &it->second.second);
        s_meshBuffers.erase(it);
    }
    if (glDeleteVertexArrays) glDeleteVertexArrays(1, &vao);
}

uint32_t GlRenderer::uploadCompressedTexture(const std::vector<uint8_t>& fileBytes,
                                              const vtf::VtfDecoder::CompressedView& view) {
    if (fileBytes.empty() || view.mips.empty() || view.width <= 0 || view.height <= 0)
        return 0;
    if (!glGenTextures || !glCompressedTexImage2D || s_s3tcDisabled) return 0;

    uint32_t internal = 0;
    switch (view.format) {
        case vtf::FORMAT_DXT1: internal = GL_COMPRESSED_RGBA_S3TC_DXT1_EXT; break;
        case vtf::FORMAT_DXT3: internal = GL_COMPRESSED_RGBA_S3TC_DXT3_EXT; break;
        case vtf::FORMAT_DXT5: internal = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT; break;
        default: return 0;
    }

    uint32_t textureId = 0;
    glGenTextures(1, &textureId);
    glBindTexture(GL_TEXTURE_2D, textureId);
    if (glGetError) glGetError(); // clear sticky errors from earlier calls

    // Level 0 decides success: a driver without S3TC raises GL_INVALID_FORMAT
    // here (or glCompressedTexImage2D is null, handled above), and we delete
    // the texture so the caller falls back to the RGBA path for this sheet.
    const vtf::VtfDecoder::MipLevel& m0 = view.mips[0];
    if (m0.size == 0 || m0.offset + m0.size > fileBytes.size() ||
        fileBytes.size() < 80 /* sanity */) {
        if (glDeleteTextures) glDeleteTextures(1, &textureId);
        glBindTexture(GL_TEXTURE_2D, 0);
        return 0;
    }
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, internal, m0.width, m0.height, 0,
                           static_cast<int>(m0.size), fileBytes.data() + m0.offset);
    if (glGetError && glGetError() != 0) {
        // Driver lacks S3TC (or data is bad): remember it so the remaining
        // sheets skip the doomed attempt and go straight to the RGBA fallback.
        s_s3tcDisabled = true;
        if (glDeleteTextures) glDeleteTextures(1, &textureId);
        glBindTexture(GL_TEXTURE_2D, 0);
        return 0;
    }

    // Remaining levels: the file's own mip chain (no glGenerateMipmap).
    int uploaded = 1;
    for (size_t lvl = 1; lvl < view.mips.size(); lvl++) {
        const auto& m = view.mips[lvl];
        if (m.size == 0 || m.offset + m.size > fileBytes.size()) break;
        glCompressedTexImage2D(GL_TEXTURE_2D, static_cast<int>(lvl), internal,
                               m.width, m.height, 0,
                               static_cast<int>(m.size), fileBytes.data() + m.offset);
        uploaded++;
    }

    int theoryLevels = 1 + static_cast<int>(std::floor(std::log2(std::max(view.width, view.height))));
    int maxLevel = uploaded - 1;
    // Thin mip chain (e.g. a 256x16 sheet shipping mipCount=1): generate the
    // rest on the driver, same as GMod does for single-mip textures.
    if (uploaded < theoryLevels && glGenerateMipmap) {
        glGenerateMipmap(GL_TEXTURE_2D);
        maxLevel = theoryLevels - 1;
    }

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, maxLevel);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    std::cout << "[GL] Uploaded compressed texture id=" << textureId << " "
              << view.width << "x" << view.height << " fmt=" << view.format
              << " mips=" << uploaded << (uploaded < theoryLevels ? " (+generated)" : "")
              << std::endl;
    return textureId;
}

uint32_t GlRenderer::uploadTexture(const std::vector<uint8_t>& rgbaData, int width, int height) {
    if (rgbaData.empty() || width <= 0 || height <= 0 || !glGenTextures) return 0;

    // Ensure the pixel buffer is large enough for width*height*4 bytes.
    size_t expected = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    // Copy only when the caller's data is short of the declared dimensions:
    // unconditionally cloning here duplicated every sheet (up to 64 MiB for a
    // 4096x4096 atlas) just to hand glTexImage2D a contiguous buffer.
    std::vector<uint8_t> padding;
    const uint8_t* pixels = rgbaData.data();
    if (rgbaData.size() < expected) {
        padding = rgbaData;
        padding.resize(expected, 0);
        pixels = padding.data();
    }

    uint32_t textureId = 0;
    glGenTextures(1, &textureId);
    glBindTexture(GL_TEXTURE_2D, textureId);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, pixels);

    // Set mipmap levels and generate mipmaps for better quality at distance
    int mipLevels = 1 + static_cast<int>(std::floor(std::log2(std::max(width, height))));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, mipLevels - 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    if (glGenerateMipmap) {
        glGenerateMipmap(GL_TEXTURE_2D);
    }

    glBindTexture(GL_TEXTURE_2D, 0);

    std::cout << "[GL] Uploaded texture id=" << textureId << " " << width << "x" << height
              << " mipLevels=" << mipLevels << std::endl;
    return textureId;
}

void GlRenderer::destroyTexture(uint32_t textureId) {
    if (!textureId || !glDeleteTextures) return;
    glDeleteTextures(1, &textureId);
}

void GlRenderer::renderMesh(uint32_t vao, int indexCount, uint32_t textureId,
                             const float* modelMatrix, int packedLight,
                             const float* colorTint, RenderMode mode) {
    if (mode == RenderMode::SKIP) return;
    uint32_t program = s_programBase;
    switch (mode) {
        case RenderMode::UNLIT: program = s_programUnlit; break;
        case RenderMode::EYE:   program = s_programEye;   break;
        default: break;
    }
    if (!vao || indexCount <= 0 || !program) return;
    if (!glUseProgram || !glBindVertexArray || !glDrawElements) return;

    // Diagnostic: clear sticky errors before our calls, then report where one appears.
    if (glGetError) glGetError();

    // Save OpenGL state
    int prevProgram = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);

    int prevTex = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);

    int prevActiveTex = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);

    // Use our shader
    glUseProgram(program);

    // Set uniforms
    float mvp[16];
    matMul4(s_viewProjection, modelMatrix, mvp);

    int mvpLoc = glGetUniformLocation(program, "u_modelViewProjection");
    if (mvpLoc >= 0) glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, mvp);

    int modelLoc = glGetUniformLocation(program, "u_modelMatrix");
    if (modelLoc >= 0) glUniformMatrix4fv(modelLoc, 1, GL_FALSE, modelMatrix);

    if (mode == RenderMode::EYE) {
        int camLoc = glGetUniformLocation(program, "u_cameraPos");
        if (camLoc >= 0) glUniform3fv(camLoc, 1, s_cameraPos);
        int pbLoc = glGetUniformLocation(program, "u_phongBoost");
        if (pbLoc >= 0) glUniform1f(pbLoc, s_phongBoost);
    }

    int texLoc = glGetUniformLocation(program, "u_texture");
    if (texLoc >= 0) glUniform1i(texLoc, 0);

    int lightLoc = glGetUniformLocation(program, "u_lightDir");
    if (lightLoc >= 0) {
        float lightDir[] = { 0.2f, 0.8f, 0.3f };
        glUniform3fv(lightLoc, 1, lightDir);
    }

    int ambLoc = glGetUniformLocation(program, "u_ambient");
    if (ambLoc >= 0) {
        glUniform1f(ambLoc, 0.4f);
    }

    int tintLoc = glGetUniformLocation(program, "u_colorTint");
    if (tintLoc >= 0) {
        if (colorTint) {
            glUniform4fv(tintLoc, 1, colorTint);
        } else {
            float white[] = {1.0f, 1.0f, 1.0f, 1.0f};
            glUniform4fv(tintLoc, 1, white);
        }
    }

    // Bind texture
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureId);

    // Capture GL state we are about to change (to restore afterwards)
    int prevDepthFunc = 0;
    glGetIntegerv(GL_DEPTH_FUNC, &prevDepthFunc);
    int prevBlendSrc = 0, prevBlendDst = 0;
    glGetIntegerv(GL_BLEND_SRC, &prevBlendSrc);
    glGetIntegerv(GL_BLEND_DST, &prevBlendDst);
    bool depthWasEnabled = glIsEnabled(GL_DEPTH_TEST) != GL_FALSE;
    bool blendWasEnabled = glIsEnabled(GL_BLEND) != GL_FALSE;

    // Set rendering state
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Draw
    glBindVertexArray(vao);
    // Rasterization probe for the first draws: samples==0 means the mesh
    // produced no fragments (culled or depth-rejected) - exactly the question
    // "is the face mesh actually drawn?".
    static int s_queryCount = 0;
    uint32_t queryId = 0;
    bool probed = glGenQueries && glBeginQuery && glEndQuery &&
                  glGetQueryObjectui64v && glDeleteQueries && s_queryCount < 64;
    if (probed) {
        glGenQueries(1, &queryId);
        glBeginQuery(GL_SAMPLES_PASSED, queryId);
    }
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    if (probed && queryId) {
        glEndQuery(GL_SAMPLES_PASSED);
        uint64_t samples = 0;
        glGetQueryObjectui64v(queryId, GL_QUERY_RESULT, &samples);
        glDeleteQueries(1, &queryId);
        s_queryCount++;
        appendDiagLine("[drawQ #" + std::to_string(s_queryCount) +
                       " vao=" + std::to_string(vao) +
                       " idx=" + std::to_string(indexCount) +
                       " mode=" + std::to_string(static_cast<int>(mode)) +
                       " samples=" + std::to_string(samples));
    }
    glBindVertexArray(0);

    // Diagnostic
    if (glGetError) {
        uint32_t err = glGetError();
        if (err) std::cerr << "[GL] renderMesh err=0x" << std::hex << err
                           << std::dec << " after DRAW (vao=" << vao
                           << " mode=" << static_cast<int>(mode) << ")" << std::endl;
    }

    // Restore state (including GL state we changed, to avoid leaking into MC renderer)
    glUseProgram(static_cast<uint32_t>(prevProgram));
    if (glGetError && glGetError() && prevProgram > 1) std::cerr << "[GL] RESTORE err after UseProgram prev=" << prevProgram << std::endl;
    glActiveTexture(static_cast<uint32_t>(prevActiveTex));
    if (glGetError && glGetError()) std::cerr << "[GL] RESTORE err after ActiveTexture prev=" << prevActiveTex << std::endl;
    glBindTexture(GL_TEXTURE_2D, static_cast<uint32_t>(prevTex));
    if (glGetError && glGetError()) std::cerr << "[GL] RESTORE err after BindTexture prev=" << prevTex << std::endl;

    // Restore depth test
    if (depthWasEnabled) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    glDepthFunc(static_cast<GLenum>(prevDepthFunc));
    if (glGetError && glGetError()) std::cerr << "[GL] RESTORE err after DepthFunc prev=" << prevDepthFunc << std::endl;
    // Restore blend
    if (blendWasEnabled) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    glBlendFunc(static_cast<GLenum>(prevBlendSrc), static_cast<GLenum>(prevBlendDst));
    if (glGetError && glGetError()) std::cerr << "[GL] RESTORE err after BlendFunc src=" << prevBlendSrc << " dst=" << prevBlendDst << std::endl;

    // Diagnostic
    if (glGetError) {
        uint32_t err = glGetError();
        if (err) std::cerr << "[GL] renderMesh err=0x" << std::hex << err
                           << std::dec << " after RESTORE (vao=" << vao << ")" << std::endl;
    }
}

void GlRenderer::setCameraPosition(float x, float y, float z) {
    s_cameraPos[0] = x; s_cameraPos[1] = y; s_cameraPos[2] = z;
}

std::string GlRenderer::dumpDrawState() {
    if (!glIsEnabled || !glGetIntegerv) return "[drawState] unavailable\n";
    char buf[256];
    int depthFuncVal = 0;
    glGetIntegerv(GL_DEPTH_FUNC, &depthFuncVal);
    uint8_t depthWrite = 1;
    if (glGetBooleanv) glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    std::snprintf(buf, sizeof(buf),
                  "[drawState] cull=%s depthTest=%s blend=%s depthWrite=%s depthFunc=0x%X\n",
                  glIsEnabled(GL_CULL_FACE) ? "ON" : "off",
                  glIsEnabled(GL_DEPTH_TEST) ? "ON" : "off",
                  glIsEnabled(GL_BLEND) ? "ON" : "off",
                  depthWrite ? "on" : "OFF",
                  static_cast<unsigned>(depthFuncVal));
    return std::string(buf);
}

std::string GlRenderer::dumpTextureAlphaStats(uint32_t textureId, const char* tag) {
    std::string out = std::string("[texReadback] ") + (tag ? tag : "?");
    if (!textureId || !glBindTexture || !glGetIntegerv ||
        !glGetTexImage || !glGetTexLevelParameteriv) {
        out += " unavailable (tex=" + std::to_string(textureId) + ")\n";
        return out;
    }
    int prevTex = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
    glBindTexture(GL_TEXTURE_2D, textureId);
    int w = 0, h = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
    out += " tex=" + std::to_string(textureId) +
           " " + std::to_string(w) + "x" + std::to_string(h);
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || (int64_t)w * h > 64LL * 1024 * 1024) {
        out += " **BAD-DIMS**\n";
        glBindTexture(GL_TEXTURE_2D, static_cast<uint32_t>(prevTex));
        return out;
    }
    if (glGetError) glGetError(); // clear sticky errors before the readback
    try {
        std::vector<uint8_t> buf((size_t)w * h * 4);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
        uint32_t err = glGetError ? glGetError() : 0;
        if (err) {
            out += " **glErr=" + std::to_string(err) + "**\n";
        } else {
            int step = w < h ? w : h;
            step = step > 256 ? step / 256 : 1;
            uint64_t n = 0, lo = 0, mid = 0, hi = 0, sum = 0;
            uint64_t rSum = 0, gSum = 0, bSum = 0, white = 0, black = 0;
            int aMin = 255, aMax = 0;
            for (int y = 0; y < h; y += step) {
                for (int x = 0; x < w; x += step) {
                    size_t base = ((size_t)y * w + x) * 4;
                    int r = buf[base], g = buf[base + 1], b = buf[base + 2];
                    int a = buf[base + 3];
                    n++; sum += a; rSum += r; gSum += g; bSum += b;
                    if (r >= 250 && g >= 250 && b >= 250) white++;
                    if (r <= 5 && g <= 5 && b <= 5) black++;
                    if (a < 8) lo++; else if (a < 248) mid++; else hi++;
                    if (a < aMin) aMin = a;
                    if (a > aMax) aMax = a;
                }
            }
            out += " samples=" + std::to_string(n) +
                   " avgA=" + std::to_string(n ? sum / n : 0) +
                   " a<8=" + std::to_string(n ? (lo * 100 / n) : 0) + "%" +
                   " a8-247=" + std::to_string(n ? (mid * 100 / n) : 0) + "%" +
                   " a>=248=" + std::to_string(n ? (hi * 100 / n) : 0) + "%" +
                   " min=" + std::to_string(aMin) +
                   " max=" + std::to_string(aMax) +
                   " rgb=(" + std::to_string(n ? rSum / n : 0) + "," +
                   std::to_string(n ? gSum / n : 0) + "," +
                   std::to_string(n ? bSum / n : 0) + ")" +
                   " white%=" + std::to_string(n ? (white * 100 / n) : 0) +
                   " black%=" + std::to_string(n ? (black * 100 / n) : 0) + "\n";
        }
    } catch (const std::exception& e) {
        out += std::string(" **exception: ") + e.what() + "**\n";
    }
    glBindTexture(GL_TEXTURE_2D, static_cast<uint32_t>(prevTex));
    return out;
}

void GlRenderer::setPhongBoost(float boost) {
    s_phongBoost = boost;
}

void GlRenderer::setViewProjection(const float* viewProjection) {
    if (!viewProjection) return;
    for (int i = 0; i < 16; i++) {
        s_viewProjection[i] = viewProjection[i];
    }
}

void GlRenderer::shutdown() {
    // Clean up all remaining mesh buffers
    for (auto& [vao, bufs] : s_meshBuffers) {
        if (bufs.first && glDeleteBuffers) glDeleteBuffers(1, &bufs.first);
        if (bufs.second && glDeleteBuffers) glDeleteBuffers(1, &bufs.second);
    }
    s_meshBuffers.clear();

    auto deleteProgram = [](uint32_t& prog) {
        if (!prog) return;
        typedef void (GL_API* GL_DELETEPROGRAM)(uint32_t);
        static GL_DELETEPROGRAM pDeleteProgram = nullptr;
        if (!pDeleteProgram) {
            pDeleteProgram = reinterpret_cast<GL_DELETEPROGRAM>(glPlatformLoadProc("glDeleteProgram"));
        }
        if (pDeleteProgram) pDeleteProgram(prog);
        prog = 0;
    };
    deleteProgram(s_programBase);
    deleteProgram(s_programUnlit);
    deleteProgram(s_programEye);
    s_initialized = false;
}
