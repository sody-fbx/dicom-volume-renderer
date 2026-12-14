// 버전 선언
#version 330 core

// 최종 출력
out vec4 FragColor;

// 단계 간 전달 : 래스터라이저가 삼각형 안에서 보간
in vec3 FragPos;            // 프래그먼트 위치(월드)
in vec3 Normal;             // 프래그먼트 법선(월드)
in vec2 TexCoords;          // 프래그먼트 텍스처 좌표

// 재질 : 난반사 색은 텍스처, 정반사는 색과 광택 지수
struct Material
{
    sampler2D diffuse;      // 난반사 텍스처(방향 아틀라스 또는 격자)
    vec3 color;             // 텍스처 알파가 0인 곳의 바탕 색
    vec3 specular;          // 정반사 색
    float shininess;        // 광택 지수
};

// 광원 : 점광원이면 position, 방향광이면 direction을 사용
struct Light
{
    bool directional;       // true = 방향광(헤드라이트), false = 점광원
    vec3 position;          // 점광원 위치(월드)
    vec3 direction;         // 방향광이 나아가는 방향(월드)
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

uniform Material material;
uniform Light light;
uniform vec3 viewPos;           // 카메라 위치(월드). 정반사 계산의 시선 방향에 사용
uniform vec2 texCoordScale;     // 텍스처 좌표 배율(격자 반복 수)
uniform bool blinn;             // true = Blinn-Phong, false = Phong
uniform vec3 componentMask;     // (ambient, diffuse, specular) 각각 1 = 켬, 0 = 끔
uniform bool showNormals;       // true = 조명 대신 월드 법선을 색으로 표시

void main()
{
    // 법선 정규화 : 보간된 법선은 길이가 1보다 짧아지므로 다시 단위 벡터로
    vec3 norm = normalize(Normal);

    // 법선 표시 : 성분 -1~1을 색 0~1로 옮김. +X 빨강, +Y 초록, +Z 파랑
    if (showNormals)
    {
        FragColor = vec4(norm * 0.5 + 0.5, 1.0);
        return;
    }

    // 난반사 색 : 텍스처 알파만큼 텍스처 색, 나머지는 바탕 색
    vec4 texel = texture(material.diffuse, TexCoords * texCoordScale);
    vec3 albedo = mix(material.color, texel.rgb, texel.a);

    // 광원 방향 L : 프래그먼트에서 광원을 향하는 단위 벡터
    vec3 lightDir = light.directional ? normalize(-light.direction) : normalize(light.position - FragPos);
    // 시선 방향 V : 프래그먼트에서 카메라를 향하는 단위 벡터
    vec3 viewDir = normalize(viewPos - FragPos);

    // 주변광 : 빛이 직접 닿지 않아도 생기는 최소 밝기(간접광의 근사)
    vec3 ambient = light.ambient * albedo;

    // 난반사(Lambert) : N * L = cos(theta). 빛이 표면에 비스듬히 들어올수록 단위 면적당 받는 빛이 줄어듦
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = light.diffuse * diff * albedo;

    // 정반사 : Phong은 반사 벡터 R과 V의 각, Blinn-Phong은 하프 벡터 H와 N의 각으로 하이라이트를 구함
    float spec = 0.0;
    if (diff > 0.0)
    {
        if (blinn)
        {
            vec3 halfwayDir = normalize(lightDir + viewDir);
            spec = pow(max(dot(norm, halfwayDir), 0.0), material.shininess * 4.0);
        }
        else
        {
            vec3 reflectDir = reflect(-lightDir, norm);
            spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);
        }
    }
    vec3 specular = light.specular * spec * material.specular;

    // 합성 : 세 성분을 더함. componentMask로 성분별 기여를 따로 볼 수 있음
    vec3 result = componentMask.x * ambient + componentMask.y * diffuse + componentMask.z * specular;
    FragColor = vec4(result, 1.0);
}
