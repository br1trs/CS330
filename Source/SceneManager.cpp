///////////////////////////////////////////////////////////////////////////////
// shadermanager.cpp
// ============
// manage the loading and rendering of 3D scenes
//
//  AUTHOR: Brian Battersby - SNHU Instructor / Computer Science
//	Created for CS-330-Computational Graphics and Visualization, Nov. 1st, 2023
///////////////////////////////////////////////////////////////////////////////

#include "SceneManager.h"

#ifndef STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#endif

#include <glm/gtx/transform.hpp>

// declaration of global variables
namespace
{
	const char* g_ModelName = "model";
	const char* g_ColorValueName = "objectColor";
	const char* g_TextureValueName = "objectTexture";
	const char* g_UseTextureName = "bUseTexture";
	const char* g_UseLightingName = "bUseLighting";
	// nombres de los uniforms nuevos para la segunda textura superpuesta
	const char* g_SecondTextureValueName = "objectTexture2";
	const char* g_UseSecondTextureName = "bUseSecondTexture";
	const char* g_TextureMixFactorName = "textureMixFactor";

	// etiquetas de las texturas de la escena, definidas una sola
	// vez para no repetir cadenas literales entre PrepareScene
	// y los metodos Render, donde un error de dedo fallaria en silencio
	const char* g_TagPlasticoNegro = "plastico_negro";
	const char* g_TagMetalNegro = "metal_negro";
	const char* g_TagPlasticoRojo = "plastico_rojo";
	const char* g_TagMadera = "madera";
	const char* g_TagCajaFrente = "caja_frente";
	const char* g_TagCajaTrasera = "caja_trasera";
	const char* g_TagCajaSpecs = "caja_specs";
	const char* g_TagCajaSuperior = "caja_superior";

	// etiquetas de los materiales que no comparten nombre
	// con una textura
	const char* g_TagPantalla = "pantalla";
	const char* g_TagEstuche = "estuche";
	// material glossy de la tarjeta de acceso, separado del
	// plastico rojo del asa para darle mas brillo propio
	const char* g_TagTarjeta = "tarjeta";

	// factor de mezcla de la segunda textura en el cuerpo de la botella
	const float g_FactorMezclaCuerpo = 0.25f;
	// alfa del estuche transparente de la tarjeta de acceso
	const float g_AlfaEstucheTarjeta = 0.3f;

	// posiciones de las fuentes de luz de la escena
	// luz principal calida, arriba y a la izquierda frontal,
	// para que las sombras caigan hacia la derecha
	const glm::vec3 g_PosLuzPrincipal = glm::vec3(-8.0f, 12.0f, 10.0f);
	// luz secundaria azul tenue, atras y a la derecha, que
	// ilumina los contornos y separa los objetos negros del fondo
	const glm::vec3 g_PosLuzSecundaria = glm::vec3(10.0f, 8.0f, -10.0f);
	// luz de relleno frontal suave, para que ninguna cara
	// quede en completa sombra
	const glm::vec3 g_PosLuzRelleno = glm::vec3(0.0f, 6.0f, 14.0f);
}

/***********************************************************
 *  SceneManager()
 *
 *  The constructor for the class
 ***********************************************************/
SceneManager::SceneManager(ShaderManager *pShaderManager)
{
	m_pShaderManager = pShaderManager;
	m_basicMeshes = new ShapeMeshes();
	// inicializar el contador de texturas cargadas
	m_loadedTextures = 0;
}

/***********************************************************
 *  ~SceneManager()
 *
 *  The destructor for the class
 ***********************************************************/
SceneManager::~SceneManager()
{
	m_pShaderManager = NULL;
	delete m_basicMeshes;
	m_basicMeshes = NULL;
	// liberar las texturas cargadas en la GPU
	DestroyGLTextures();
}

/***********************************************************
 *  CreateGLTexture()
 *
 *  This method is used for loading textures from image files,
 *  configuring the texture mapping parameters in OpenGL,
 *  generating the mipmaps, and loading the read texture into
 *  the next available texture slot in memory.
 ***********************************************************/
bool SceneManager::CreateGLTexture(const char* filename, std::string tag)
{
	int width = 0;
	int height = 0;
	int colorChannels = 0;
	GLuint textureID = 0;

	// no cargar mas texturas de las que caben en el arreglo
	const int maxTexturas = (int)(sizeof(m_textureIDs) / sizeof(m_textureIDs[0]));
	if (m_loadedTextures >= maxTexturas)
	{
		std::cout << "No hay slots libres para la textura: " << filename << std::endl;
		return false;
	}

	// indicate to always flip images vertically when loaded
	stbi_set_flip_vertically_on_load(true);

	// try to parse the image data from the specified image file
	unsigned char* image = stbi_load(
		filename,
		&width,
		&height,
		&colorChannels,
		0);

	// if the image was successfully read from the image file
	if (image)
	{
		std::cout << "Successfully loaded image:" << filename << ", width:" << width << ", height:" << height << ", channels:" << colorChannels << std::endl;

		glGenTextures(1, &textureID);
		glBindTexture(GL_TEXTURE_2D, textureID);

		// alinear la lectura a 1 byte, necesario para imagenes
		// cuyo ancho en pixeles no es multiplo de 4
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

		// set the texture wrapping parameters
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		// set texture filtering parameters
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		// if the loaded image is in RGB format
		if (colorChannels == 3)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, image);
		// if the loaded image is in RGBA format - it supports transparency
		else if (colorChannels == 4)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image);
		else
		{
			std::cout << "Not implemented to handle image with " << colorChannels << " channels" << std::endl;
			return false;
		}

		// generate the texture mipmaps for mapping textures to lower resolutions
		glGenerateMipmap(GL_TEXTURE_2D);

		// free the image data from local memory
		stbi_image_free(image);
		glBindTexture(GL_TEXTURE_2D, 0); // Unbind the texture

		// register the loaded texture and associate it with the special tag string
		m_textureIDs[m_loadedTextures].ID = textureID;
		m_textureIDs[m_loadedTextures].tag = tag;
		m_loadedTextures++;

		return true;
	}

	std::cout << "Could not load image:" << filename << std::endl;

	// Error loading the image
	return false;
}

/***********************************************************
 *  BindGLTextures()
 *
 *  This method is used for binding the loaded textures to
 *  OpenGL texture memory slots.  There are up to 16 slots.
 ***********************************************************/
void SceneManager::BindGLTextures()
{
	for (int i = 0; i < m_loadedTextures; i++)
	{
		// bind textures on corresponding texture units
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, m_textureIDs[i].ID);
	}
}

/***********************************************************
 *  DestroyGLTextures()
 *
 *  This method is used for freeing the memory in all the
 *  used texture memory slots.
 ***********************************************************/
void SceneManager::DestroyGLTextures()
{
	for (int i = 0; i < m_loadedTextures; i++)
	{
		// liberar la textura de la GPU
		glDeleteTextures(1, &m_textureIDs[i].ID);
	}
}

/***********************************************************
 *  FindTextureID()
 *
 *  This method is used for getting an ID for the previously
 *  loaded texture bitmap associated with the passed in tag.
 ***********************************************************/
int SceneManager::FindTextureID(std::string tag)
{
	int textureID = -1;
	int index = 0;
	bool bFound = false;

	while ((index < m_loadedTextures) && (bFound == false))
	{
		if (m_textureIDs[index].tag.compare(tag) == 0)
		{
			textureID = m_textureIDs[index].ID;
			bFound = true;
		}
		else
			index++;
	}

	return(textureID);
}

/***********************************************************
 *  FindTextureSlot()
 *
 *  This method is used for getting a slot index for the previously
 *  loaded texture bitmap associated with the passed in tag.
 ***********************************************************/
int SceneManager::FindTextureSlot(std::string tag)
{
	int textureSlot = -1;
	int index = 0;
	bool bFound = false;

	while ((index < m_loadedTextures) && (bFound == false))
	{
		if (m_textureIDs[index].tag.compare(tag) == 0)
		{
			textureSlot = index;
			bFound = true;
		}
		else
			index++;
	}

	return(textureSlot);
}

/***********************************************************
 *  FindMaterial()
 *
 *  This method is used for getting a material from the previously
 *  defined materials list that is associated with the passed in tag.
 ***********************************************************/
bool SceneManager::FindMaterial(std::string tag, OBJECT_MATERIAL& material)
{
	if (m_objectMaterials.size() == 0)
	{
		return(false);
	}

	int index = 0;
	bool bFound = false;
	while ((index < (int)m_objectMaterials.size()) && (bFound == false))
	{
		if (m_objectMaterials[index].tag.compare(tag) == 0)
		{
			bFound = true;
			material.ambientColor = m_objectMaterials[index].ambientColor;
			material.ambientStrength = m_objectMaterials[index].ambientStrength;
			material.diffuseColor = m_objectMaterials[index].diffuseColor;
			material.specularColor = m_objectMaterials[index].specularColor;
			material.shininess = m_objectMaterials[index].shininess;
		}
		else
		{
			index++;
		}
	}

	return(true);
}

/***********************************************************
 *  SetTransformations()
 *
 *  This method is used for setting the transform buffer
 *  using the passed in transformation values.
 ***********************************************************/
void SceneManager::SetTransformations(
	glm::vec3 scaleXYZ,
	float XrotationDegrees,
	float YrotationDegrees,
	float ZrotationDegrees,
	glm::vec3 positionXYZ)
{
	// variables for this method
	glm::mat4 modelView;
	glm::mat4 scale;
	glm::mat4 rotationX;
	glm::mat4 rotationY;
	glm::mat4 rotationZ;
	glm::mat4 translation;

	// set the scale value in the transform buffer
	scale = glm::scale(scaleXYZ);
	// set the rotation values in the transform buffer
	rotationX = glm::rotate(glm::radians(XrotationDegrees), glm::vec3(1.0f, 0.0f, 0.0f));
	rotationY = glm::rotate(glm::radians(YrotationDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
	rotationZ = glm::rotate(glm::radians(ZrotationDegrees), glm::vec3(0.0f, 0.0f, 1.0f));
	// set the translation value in the transform buffer
	translation = glm::translate(positionXYZ);

	modelView = translation * rotationX * rotationY * rotationZ * scale;

	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setMat4Value(g_ModelName, modelView);
	}
}

/***********************************************************
 *  SetShaderColor()
 *
 *  This method is used for setting the passed in color
 *  into the shader for the next draw command
 ***********************************************************/
void SceneManager::SetShaderColor(
	float redColorValue,
	float greenColorValue,
	float blueColorValue,
	float alphaValue)
{
	// variables for this method
	glm::vec4 currentColor;

	currentColor.r = redColorValue;
	currentColor.g = greenColorValue;
	currentColor.b = blueColorValue;
	currentColor.a = alphaValue;

	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setIntValue(g_UseTextureName, false);
		// apagar tambien la segunda textura para que no se
		// herede la mezcla en los objetos que solo usan color
		m_pShaderManager->setIntValue(g_UseSecondTextureName, false);
		m_pShaderManager->setVec4Value(g_ColorValueName, currentColor);
	}
}

/***********************************************************
 *  SetShaderTexture()
 *
 *  This method is used for setting the texture data
 *  associated with the passed in ID into the shader.
 ***********************************************************/
void SceneManager::SetShaderTexture(
	std::string textureTag)
{
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setIntValue(g_UseTextureName, true);
		// apagar la segunda textura para que la mezcla solo se
		// aplique donde se pida explicitamente
		m_pShaderManager->setIntValue(g_UseSecondTextureName, false);

		int textureID = -1;
		textureID = FindTextureSlot(textureTag);
		m_pShaderManager->setSampler2DValue(g_TextureValueName, textureID);
	}
}

/***********************************************************
 *  SetShaderSecondTexture()
 *
 *  Este metodo activa una segunda textura que se superpone
 *  a la principal en el shader. El factor de mezcla indica
 *  que tanto pesa la segunda textura, de 0.0 a 1.0.
 ***********************************************************/
void SceneManager::SetShaderSecondTexture(
	std::string textureTag,
	float mixFactor)
{
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setIntValue(g_UseSecondTextureName, true);

		int textureID = -1;
		textureID = FindTextureSlot(textureTag);
		m_pShaderManager->setSampler2DValue(g_SecondTextureValueName, textureID);
		m_pShaderManager->setFloatValue(g_TextureMixFactorName, mixFactor);
	}
}

/***********************************************************
 *  SetTextureUVScale()
 *
 *  This method is used for setting the texture UV scale
 *  values into the shader.
 ***********************************************************/
void SceneManager::SetTextureUVScale(float u, float v)
{
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setVec2Value("UVscale", glm::vec2(u, v));
	}
}

/***********************************************************
 *  SetShaderMaterial()
 *
 *  This method is used for passing the material values
 *  into the shader.
 ***********************************************************/
void SceneManager::SetShaderMaterial(
	std::string materialTag)
{
	if (m_objectMaterials.size() > 0)
	{
		OBJECT_MATERIAL material;
		bool bReturn = false;

		bReturn = FindMaterial(materialTag, material);
		if (bReturn == true)
		{
			m_pShaderManager->setVec3Value("material.ambientColor", material.ambientColor);
			m_pShaderManager->setFloatValue("material.ambientStrength", material.ambientStrength);
			m_pShaderManager->setVec3Value("material.diffuseColor", material.diffuseColor);
			m_pShaderManager->setVec3Value("material.specularColor", material.specularColor);
			m_pShaderManager->setFloatValue("material.shininess", material.shininess);
		}
	}
}

/***********************************************************
 *  EnableLighting()
 *
 *  Este metodo enciende o apaga el calculo de iluminacion
 *  Phong en el fragment shader mediante el uniform
 *  bUseLighting.
 ***********************************************************/
void SceneManager::EnableLighting(bool bEnable)
{
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setIntValue(g_UseLightingName, bEnable);
	}
}

/***********************************************************
 *  SetupSceneLights()
 *
 *  Este metodo configura las fuentes de luz de la escena en
 *  el shader. Se usan 3 luces puntuales y un cuarto slot que
 *  solo aporta luz ambiental, siguiendo el modelo Phong
 *  ambiental, difusa y especular.
 *
 *  Luz 0 principal calida, arriba y a la izquierda frontal.
 *  Luz 1 secundaria azul tenue, atras y a la derecha.
 *  Luz 2 de relleno frontal suave, nada queda en sombra total.
 *  Luz 3 ambiental neutra, sin componente difusa ni especular.
 ***********************************************************/
void SceneManager::SetupSceneLights()
{
	if (NULL == m_pShaderManager)
	{
		return;
	}

	// luz principal calida, define el volumen de la botella
	// y las esquinas de la caja, con un tono naranja suave
	// como de lampara de escritorio para un ambiente acogedor
	m_pShaderManager->setVec3Value("lightSources[0].position", g_PosLuzPrincipal);
	m_pShaderManager->setVec3Value("lightSources[0].ambientColor", 0.0f, 0.0f, 0.0f);
	m_pShaderManager->setVec3Value("lightSources[0].diffuseColor", 0.85f, 0.70f, 0.50f);
	m_pShaderManager->setVec3Value("lightSources[0].specularColor", 1.0f, 0.85f, 0.65f);
	m_pShaderManager->setFloatValue("lightSources[0].focalStrength", 32.0f);
	m_pShaderManager->setFloatValue("lightSources[0].specularIntensity", 0.5f);

	// luz secundaria azul tenue, separa los objetos negros
	// del fondo iluminando sus contornos
	m_pShaderManager->setVec3Value("lightSources[1].position", g_PosLuzSecundaria);
	m_pShaderManager->setVec3Value("lightSources[1].ambientColor", 0.0f, 0.0f, 0.0f);
	m_pShaderManager->setVec3Value("lightSources[1].diffuseColor", 0.12f, 0.15f, 0.22f);
	m_pShaderManager->setVec3Value("lightSources[1].specularColor", 0.25f, 0.30f, 0.45f);
	m_pShaderManager->setFloatValue("lightSources[1].focalStrength", 32.0f);
	m_pShaderManager->setFloatValue("lightSources[1].specularIntensity", 0.15f);

	// luz de relleno frontal suave con tinte calido, evita
	// que las caras que miran a la camara queden oscuras
	// su exponente bajo y su especular moderado producen un
	// brillo amplio sobre las superficies planas brillantes
	m_pShaderManager->setVec3Value("lightSources[2].position", g_PosLuzRelleno);
	m_pShaderManager->setVec3Value("lightSources[2].ambientColor", 0.0f, 0.0f, 0.0f);
	m_pShaderManager->setVec3Value("lightSources[2].diffuseColor", 0.28f, 0.25f, 0.20f);
	m_pShaderManager->setVec3Value("lightSources[2].specularColor", 0.10f, 0.10f, 0.10f);
	m_pShaderManager->setFloatValue("lightSources[2].focalStrength", 4.0f);
	m_pShaderManager->setFloatValue("lightSources[2].specularIntensity", 0.4f);

	// luz ambiental con un leve tinte calido, para que las
	// sombras no se vean grises frias, solo aporta el
	// componente ambiental del modelo Phong
	m_pShaderManager->setVec3Value("lightSources[3].position", 0.0f, 10.0f, 0.0f);
	m_pShaderManager->setVec3Value("lightSources[3].ambientColor", 0.16f, 0.14f, 0.11f);
	m_pShaderManager->setVec3Value("lightSources[3].diffuseColor", 0.0f, 0.0f, 0.0f);
	m_pShaderManager->setVec3Value("lightSources[3].specularColor", 0.0f, 0.0f, 0.0f);
	m_pShaderManager->setFloatValue("lightSources[3].focalStrength", 1.0f);
	m_pShaderManager->setFloatValue("lightSources[3].specularIntensity", 0.0f);

	// encender el calculo de iluminacion en el shader
	EnableLighting(true);
}

/***********************************************************
 *  DefineObjectMaterials()
 *
 *  Este metodo llena la lista de materiales de la escena.
 *  Cada material describe como reacciona una superficie a la
 *  luz Phong, color ambiental, color difuso, color especular
 *  y brillo. La fuerza ambiental va baja porque el shader
 *  suma la componente ambiental por cada fuente de luz.
 ***********************************************************/
void SceneManager::DefineObjectMaterials()
{
	OBJECT_MATERIAL material;

	// madera clara del escritorio, dispersa la luz de forma
	// uniforme con rugosidad media, sin parecer plastica
	// el difuso va bajo y calido para resaltar la veta de la
	// textura, que es muy clara y se lava con luz intensa
	material.ambientColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.ambientStrength = 0.2f;
	material.diffuseColor = glm::vec3(0.50f, 0.47f, 0.43f);
	material.specularColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.shininess = 0.5f;
	material.tag = g_TagMadera;
	m_objectMaterials.push_back(material);

	// plastico negro granulado del cuerpo de la botella y
	// del carton de la caja del mouse
	material.ambientColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.ambientStrength = 0.2f;
	material.diffuseColor = glm::vec3(0.70f, 0.70f, 0.70f);
	material.specularColor = glm::vec3(0.30f, 0.30f, 0.30f);
	material.shininess = 1.5f;
	material.tag = g_TagPlasticoNegro;
	m_objectMaterials.push_back(material);

	// metal pintado de la botella y del soporte del monitor,
	// superficie lisa con reflejos especulares concentrados
	material.ambientColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.ambientStrength = 0.2f;
	material.diffuseColor = glm::vec3(0.70f, 0.70f, 0.70f);
	material.specularColor = glm::vec3(0.80f, 0.80f, 0.80f);
	material.shininess = 4.0f;
	material.tag = g_TagMetalNegro;
	m_objectMaterials.push_back(material);

	// plastico rojo del asa de la botella, especular alto
	// para que el reflejo se note al mover la camara
	material.ambientColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.ambientStrength = 0.2f;
	material.diffuseColor = glm::vec3(0.70f, 0.70f, 0.70f);
	material.specularColor = glm::vec3(0.70f, 0.70f, 0.70f);
	material.shininess = 4.0f;
	material.tag = g_TagPlasticoRojo;
	m_objectMaterials.push_back(material);

	// carton impreso de las caras de la caja del mouse,
	// brillo especular bajo como el empaque real
	material.ambientColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.ambientStrength = 0.2f;
	material.diffuseColor = glm::vec3(0.75f, 0.75f, 0.75f);
	material.specularColor = glm::vec3(0.05f, 0.05f, 0.05f);
	material.shininess = 0.5f;
	material.tag = g_TagCajaFrente;
	m_objectMaterials.push_back(material);
	material.tag = g_TagCajaTrasera;
	m_objectMaterials.push_back(material);
	material.tag = g_TagCajaSpecs;
	m_objectMaterials.push_back(material);
	material.tag = g_TagCajaSuperior;
	m_objectMaterials.push_back(material);

	// pantalla del monitor, el brillo viene casi todo del
	// componente ambiental para que se vea luminosa y pareja
	// como una pantalla encendida, sin gradiente de un lado
	// ni manchas especulares que oculten su contenido
	material.ambientColor = glm::vec3(0.35f, 0.35f, 0.35f);
	material.ambientStrength = 0.5f;
	material.diffuseColor = glm::vec3(0.05f, 0.05f, 0.05f);
	material.specularColor = glm::vec3(0.02f, 0.02f, 0.02f);
	material.shininess = 0.1f;
	material.tag = g_TagPantalla;
	m_objectMaterials.push_back(material);

	// plastico transparente del estuche de la tarjeta,
	// brillo especular muy alto como el vinilo brillante,
	// el destello recorre la superficie al mover la camara
	material.ambientColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.ambientStrength = 0.2f;
	material.diffuseColor = glm::vec3(0.80f, 0.80f, 0.80f);
	material.specularColor = glm::vec3(1.0f, 1.0f, 1.0f);
	material.shininess = 12.0f;
	material.tag = g_TagEstuche;
	m_objectMaterials.push_back(material);

	// tarjeta de acceso glossy, especular alto para que el
	// reflejo de la luz principal se note sobre su superficie
	// plana y cambie de posicion al mover la camara
	material.ambientColor = glm::vec3(0.10f, 0.10f, 0.10f);
	material.ambientStrength = 0.2f;
	material.diffuseColor = glm::vec3(0.70f, 0.70f, 0.70f);
	material.specularColor = glm::vec3(0.90f, 0.90f, 0.90f);
	material.shininess = 10.0f;
	material.tag = g_TagTarjeta;
	m_objectMaterials.push_back(material);
}

/**************************************************************/
/*** STUDENTS CAN MODIFY the code in the methods BELOW for  ***/
/*** preparing and rendering their own 3D replicated scenes.***/
/*** Please refer to the code in the OpenGL sample project  ***/
/*** for assistance.                                        ***/
/**************************************************************/


/***********************************************************
 *  PrepareScene()
 *
 *  This method is used for preparing the 3D scene by loading
 *  the shapes, textures in memory to support the 3D scene 
 *  rendering
 ***********************************************************/
void SceneManager::PrepareScene()
{
	// only one instance of a particular mesh needs to be
	// loaded in memory no matter how many times it is drawn
	// in the rendered 3D scene

	m_basicMeshes->LoadPlaneMesh();
	m_basicMeshes->LoadCylinderMesh();			// cuerpo y tapa de la botella
	m_basicMeshes->LoadTaperedCylinderMesh();	// cuello/hombro de la botella
	m_basicMeshes->LoadTorusMesh();				// asa de la tapa de la botella
	m_basicMeshes->LoadBoxMesh();				// monitor, caja del mouse y tarjeta

	// cargar las texturas de la escena, las rutas son relativas
	// a la carpeta del proyecto igual que los shaders, y cada
	// carga ya avisa por consola si el archivo falla

	// texturas de la botella de agua
	CreateGLTexture("Source/black_grainy_plastic_89_07_2.jpg", g_TagPlasticoNegro);
	CreateGLTexture("Source/black_rough_painted_metal_70_90_basecolor_diffuse.jpg", g_TagMetalNegro);
	CreateGLTexture("Source/red_plastic_74_32_2.jpg", g_TagPlasticoRojo);
	// textura de madera clara de la superficie del escritorio
	CreateGLTexture("Source/madera_clara.jpg", g_TagMadera);
	// fotos reales de cada cara de la caja del mouse
	CreateGLTexture("Source/caja_frente.jpg", g_TagCajaFrente);
	CreateGLTexture("Source/caja_trasera.jpg", g_TagCajaTrasera);
	CreateGLTexture("Source/caja_specs.jpg", g_TagCajaSpecs);
	CreateGLTexture("Source/caja_superior.jpg", g_TagCajaSuperior);
	// imagen de la pantalla encendida del monitor
	CreateGLTexture("Source/pantalla.jpg", g_TagPantalla);

	// activar las texturas cargadas en los slots de OpenGL
	BindGLTextures();

	// definir los materiales de cada superficie de la escena,
	// se usan al dibujar para que cada objeto reaccione a la
	// luz segun su acabado real
	DefineObjectMaterials();
}

/***********************************************************
 *  RenderScene()
 *
 *  This method is used for rendering the 3D scene by 
 *  transforming and drawing the basic 3D shapes
 ***********************************************************/
void SceneManager::RenderScene()
{
	// activar el blending para que el estuche transparente de la
	// tarjeta deje ver lo que tiene adentro y debajo
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	// configurar las fuentes de luz de la escena en el shader,
	// los valores no cambian entre cuadros pero se repiten
	// para garantizar que el programa activo los tenga
	SetupSceneLights();

	// declare the variables for the transformations
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;

	/******************************************************************/
	/*** PLANO BASE - superficie del escritorio de la imagen 2D,    ***/
	/*** sirve de apoyo para la botella y los demas objetos         ***/
	/******************************************************************/
	/*** Set needed transformations before drawing the basic mesh.  ***/
	/*** This same ordering of code should be used for transforming ***/
	/*** and drawing all the basic 3D shapes.						***/
	/******************************************************************/
	// set the XYZ scale for the mesh
	// la escala amplia el plano para cubrir toda el area del escritorio
	scaleXYZ = glm::vec3(20.0f, 1.0f, 10.0f);

	// set the XYZ rotation for the mesh
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// set the XYZ position for the mesh
	positionXYZ = glm::vec3(0.0f, 0.0f, 0.0f);

	// set the transformations into memory to be used on the drawn meshes
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// textura de madera clara repetida 4x3, la repeticion hace
	// visible la veta sobre el plano amplio y deja apreciar
	// como la luz se refleja en la superficie del escritorio
	SetShaderTexture(g_TagMadera);
	SetTextureUVScale(4.0f, 3.0f);
	// material de madera con rugosidad media, el plano refleja
	// la luz de forma suave y uniforme
	SetShaderMaterial(g_TagMadera);

	// draw the mesh with transformation values
	m_basicMeshes->DrawPlaneMesh();
	/****************************************************************/

	// dibujar la botella de agua replicada de la imagen 2D
	RenderBotella();

	// dibujar el resto de los objetos de la imagen de referencia
	RenderMonitor();
	RenderCajaMouse();
	RenderTarjeta();
}

/***********************************************************
 *  RenderBotella()
 *
 *  Este metodo dibuja la botella de agua Takeya de la imagen
 *  2D de referencia. El objeto complejo se construye con 4
 *  formas 3D basicas, cilindro para el cuerpo, cilindro
 *  conico para el cuello, cilindro para la tapa y toroide
 *  para el asa.
 ***********************************************************/
void SceneManager::RenderBotella()
{
	// declarar las variables para las transformaciones
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;

	/******************************************************************/
	/*** CUERPO DE LA BOTELLA - cilindro vertical de color oscuro   ***/
	/******************************************************************/
	// NOTA - la malla del cilindro tiene radio 1 y altura 1,
	// con la base en y=0, no esta centrada en el origen

	// escala con radio 0.9 (diametro 1.8) y altura de 5 unidades
	scaleXYZ = glm::vec3(0.9f, 5.0f, 0.9f);

	// sin rotaciones, el cilindro ya va de pie
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion a la izquierda de la escena, con la base en y=0
	// apoyada directamente sobre la mesa
	positionXYZ = glm::vec3(-4.0f, 0.0f, 0.0f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// textura de plastico negro granulado, la circunferencia y la
	// altura del cuerpo son casi iguales asi que va 1x1 sin estirarse
	SetShaderTexture(g_TagPlasticoNegro);
	SetTextureUVScale(1.0f, 1.0f);
	// se superpone la textura de metal con poco peso para simular
	// el desgaste y la variacion del acabado de la botella real
	SetShaderSecondTexture(g_TagMetalNegro, g_FactorMezclaCuerpo);
	// material de plastico con brillo medio para el cuerpo
	SetShaderMaterial(g_TagPlasticoNegro);

	// dibujar el cuerpo completo con tapa y base
	m_basicMeshes->DrawCylinderMesh();

	/******************************************************************/
	/*** CUELLO - cilindro conico que une el cuerpo con la tapa     ***/
	/******************************************************************/
	// escala con el mismo radio del cuerpo y altura de 0.6,
	// la malla conica se estrecha hacia arriba y forma el hombro
	scaleXYZ = glm::vec3(0.9f, 0.6f, 0.9f);

	// sin rotaciones, tambien va de pie
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion con la base justo encima del cuerpo,
	// que termina en y=5.0
	positionXYZ = glm::vec3(-4.0f, 5.0f, 0.0f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// textura de metal pintado rugoso para el cuello
	SetShaderTexture(g_TagMetalNegro);
	SetTextureUVScale(2.0f, 1.0f);
	// material metalico con reflejos especulares concentrados
	SetShaderMaterial(g_TagMetalNegro);

	// dibujar el cuello conico
	m_basicMeshes->DrawTaperedCylinderMesh();

	/******************************************************************/
	/*** TAPA - cilindro corto encima del cuello                    ***/
	/******************************************************************/
	// escala con radio 0.5, casi igual al radio superior del
	// cuello (0.45), y altura de 0.8 unidades
	scaleXYZ = glm::vec3(0.5f, 0.8f, 0.5f);

	// sin rotaciones, tambien va de pie
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion encima del cuello, que termina en 5.0 + 0.6 = 5.6
	positionXYZ = glm::vec3(-4.0f, 5.6f, 0.0f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// la misma textura de metal del cuello mantiene la tapa coherente
	SetShaderTexture(g_TagMetalNegro);
	SetTextureUVScale(1.0f, 1.0f);
	// material metalico igual que el cuello
	SetShaderMaterial(g_TagMetalNegro);

	// dibujar la tapa completa
	m_basicMeshes->DrawCylinderMesh();

	/******************************************************************/
	/*** ASA - toroide vertical encima de la tapa                   ***/
	/******************************************************************/
	// escala del aro, la malla del toroide tiene radio mayor 1
	// y radio de tubo 0.1, y ya nace vertical en el plano XY
	scaleXYZ = glm::vec3(0.55f, 0.55f, 0.55f);

	// sin rotaciones, el toroide ya queda vertical y de frente
	// a la camara, como el asa de la imagen 2D de referencia
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion centrada encima de la tapa, que termina en
	// 5.6 + 0.8 = 6.4, con el centro del aro en 6.9
	positionXYZ = glm::vec3(-4.0f, 6.9f, 0.0f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// textura de plastico rojo como acento de color del asa
	SetShaderTexture(g_TagPlasticoRojo);
	SetTextureUVScale(1.0f, 1.0f);
	// material de plastico rojo con brillo especular medio
	SetShaderMaterial(g_TagPlasticoRojo);

	// dibujar el asa de la botella
	m_basicMeshes->DrawTorusMesh();
}

/***********************************************************
 *  RenderMonitor()
 *
 *  Este metodo dibuja el monitor de la imagen 2D de
 *  referencia. El objeto se construye con 3 cajas, una
 *  caja plana y ancha para la pantalla negra, una caja
 *  delgada para el cuello del soporte y una caja plana
 *  para la base rectangular gris.
 ***********************************************************/
void SceneManager::RenderMonitor()
{
	// declarar las variables para las transformaciones
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;

	// NOTA - la malla de la caja esta centrada en el origen
	// y mide 1x1x1, asi que la posicion marca su centro

	/******************************************************************/
	/*** BASE DEL SOPORTE - caja plana rectangular gris metalica    ***/
	/******************************************************************/
	// escala de 3 x 0.15 x 2, una placa delgada y estable
	scaleXYZ = glm::vec3(3.0f, 0.15f, 2.0f);

	// sin rotaciones
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion al fondo y centro de la escena, con la base
	// de la placa apoyada sobre el escritorio
	positionXYZ = glm::vec3(0.0f, 0.075f, -3.5f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// textura de metal para el acabado gris del soporte
	SetShaderTexture(g_TagMetalNegro);
	SetTextureUVScale(2.0f, 2.0f);
	// material metalico para la base del soporte
	SetShaderMaterial(g_TagMetalNegro);

	// dibujar la base del soporte
	m_basicMeshes->DrawBoxMesh();

	/******************************************************************/
	/*** CUELLO DEL SOPORTE - caja delgada vertical                 ***/
	/******************************************************************/
	// escala de 0.4 x 1.5 x 0.2, une la base con la pantalla
	scaleXYZ = glm::vec3(0.4f, 1.5f, 0.2f);

	// sin rotaciones
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion centrada sobre la base, que termina en y=0.15,
	// el centro del cuello queda en 0.15 + 0.75 = 0.9
	positionXYZ = glm::vec3(0.0f, 0.9f, -3.5f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// el mismo metal de la base para que el soporte se vea de una pieza
	SetShaderTexture(g_TagMetalNegro);
	SetTextureUVScale(1.0f, 1.0f);
	// material metalico igual que la base
	SetShaderMaterial(g_TagMetalNegro);

	// dibujar el cuello del soporte
	m_basicMeshes->DrawBoxMesh();

	/******************************************************************/
	/*** PANTALLA - caja ancha y delgada de color negro             ***/
	/******************************************************************/
	// escala de 9 x 5 x 0.3, formato panoramico como el monitor real
	scaleXYZ = glm::vec3(9.0f, 5.0f, 0.3f);

	// sin rotaciones, queda de frente a la camara
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion encima del cuello, que termina en 0.15 + 1.5 = 1.65,
	// el centro de la pantalla queda en 1.65 + 2.5 = 4.15
	positionXYZ = glm::vec3(0.0f, 4.15f, -3.5f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	SetShaderColor(0.02f, 0.02f, 0.03f, 1.0f); // negro del marco del monitor
	// material de pantalla con especular casi nulo, evita la
	// mancha blanca que ocultaria la forma del marco
	SetShaderMaterial(g_TagPantalla);

	// dibujar el marco del monitor
	m_basicMeshes->DrawBoxMesh();

	// plano con la imagen de la pantalla encendida, queda un
	// poco por delante de la cara frontal de la caja negra y
	// mas pequeno que ella, dejando un borde negro de marco
	// la caja mide 9x5, el plano 8.4x4.4 deja un borde de 0.3
	RenderCaraPlana(g_TagPantalla, g_TagPantalla, glm::vec2(4.2f, 2.2f),
		90.0f, 0.0f, 0.0f, glm::vec3(0.0f, 4.15f, -3.34f));
}

/***********************************************************
 *  RenderCajaMouse()
 *
 *  Este metodo dibuja la caja del mouse Logitech MX Master
 *  3S de la imagen 2D de referencia. La malla de caja repite
 *  la misma textura en las 6 caras, asi que el objeto se
 *  construye con una caja negra de cuerpo y 5 planos
 *  delgados, uno por cara visible, cada uno con la foto real
 *  de ese panel de la caja fisica.
 ***********************************************************/
void SceneManager::RenderCajaMouse()
{
	// declarar las variables para las transformaciones
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;

	/******************************************************************/
	/*** CUERPO DE LA CAJA - caja negra de pie                      ***/
	/******************************************************************/
	// escala de 2.2 x 2.8 x 0.9, proporciones de la caja real
	scaleXYZ = glm::vec3(2.2f, 2.8f, 0.9f);

	// sin rotaciones, la caja va de frente a la camara
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;

	// posicion a la derecha de la escena, con el centro a
	// media altura para que la base quede apoyada en y=0
	positionXYZ = glm::vec3(5.5f, 1.4f, 0.0f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	SetShaderColor(0.05f, 0.05f, 0.06f, 1.0f); // negro del carton de la caja
	// material de plastico negro con brillo bajo para el carton
	SetShaderMaterial(g_TagPlasticoNegro);

	// dibujar el cuerpo de la caja
	m_basicMeshes->DrawBoxMesh();

	// caras texturizadas de la caja, cada plano va desplazado 0.01
	// hacia afuera de su cara para que no pelee con la caja al dibujar

	// cara frontal con la foto del frente de la caja, el plano se
	// rota 90 grados en X para quedar vertical y de frente
	RenderCaraPlana(g_TagCajaFrente, g_TagCajaFrente, glm::vec2(1.1f, 1.4f),
		90.0f, 0.0f, 0.0f, glm::vec3(5.5f, 1.4f, 0.46f));

	// cara trasera con la foto del panel legal, se rota -90 en X
	// y 180 en Y para que mire hacia atras sin voltear la imagen
	RenderCaraPlana(g_TagCajaTrasera, g_TagCajaTrasera, glm::vec2(1.1f, 1.4f),
		-90.0f, 180.0f, 0.0f, glm::vec3(5.5f, 1.4f, -0.46f));

	// lateral derecho con la foto de las specs, rotado 90 en X
	// y -90 en Z para mirar hacia la derecha
	RenderCaraPlana(g_TagCajaSpecs, g_TagCajaSpecs, glm::vec2(0.45f, 1.4f),
		90.0f, 0.0f, -90.0f, glm::vec3(6.61f, 1.4f, 0.0f));

	// lateral izquierdo con la misma foto de las specs, la caja
	// real trae el panel de codigos de barras en la cara inferior
	RenderCaraPlana(g_TagCajaSpecs, g_TagCajaSpecs, glm::vec2(0.45f, 1.4f),
		90.0f, 0.0f, 90.0f, glm::vec3(4.39f, 1.4f, 0.0f));

	// cara superior con la foto de la tapa, sin rotaciones porque
	// la malla del plano ya mira hacia arriba
	RenderCaraPlana(g_TagCajaSuperior, g_TagCajaSuperior, glm::vec2(1.1f, 0.45f),
		0.0f, 0.0f, 0.0f, glm::vec3(5.5f, 2.81f, 0.0f));
}

/***********************************************************
 *  RenderCaraPlana()
 *
 *  Metodo auxiliar que dibuja un plano texturizado sobre una
 *  cara de la caja del mouse, siguiendo el patron de escala,
 *  rotacion, posicion, textura y dibujo. Recibe el material
 *  de la cara para que el carton impreso reaccione a la luz
 *  con un brillo especular bajo.
 ***********************************************************/
void SceneManager::RenderCaraPlana(
	std::string textureTag,
	std::string materialTag,
	glm::vec2 escalaCara,
	float XrotationDegrees,
	float YrotationDegrees,
	float ZrotationDegrees,
	glm::vec3 positionXYZ)
{
	// NOTA - la malla del plano mide 2x2 en XZ con la normal
	// hacia arriba, al rotarla 90 grados en X queda vertical
	// y de frente, y su coordenada z local pasa a ser la
	// altura en el mundo

	// la malla mide 2x2, asi que la escala es la mitad del
	// tamano real de la cara
	glm::vec3 scaleXYZ = glm::vec3(escalaCara.x, 1.0f, escalaCara.y);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	SetShaderTexture(textureTag);
	SetTextureUVScale(1.0f, 1.0f);
	// material del carton impreso de la cara
	SetShaderMaterial(materialTag);

	// dibujar el plano de la cara
	m_basicMeshes->DrawPlaneMesh();
}

/***********************************************************
 *  RenderTarjeta()
 *
 *  Este metodo dibuja la tarjeta de acceso de la imagen 2D
 *  de referencia. El objeto se construye con 2 cajas planas,
 *  la tarjeta roja que va adentro y un estuche de plastico
 *  transparente que la envuelve y la deja ver a traves.
 ***********************************************************/
void SceneManager::RenderTarjeta()
{
	// declarar las variables para las transformaciones
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;

	/******************************************************************/
	/*** TARJETA INTERIOR - caja plana roja dentro del estuche      ***/
	/******************************************************************/
	// escala de 1.0 x 0.02 x 1.2, delgada como una tarjeta real
	scaleXYZ = glm::vec3(1.0f, 0.02f, 1.2f);

	// rotacion leve de 15 grados en Y, igual que la tarjeta
	// tirada sobre el escritorio en la imagen de referencia
	XrotationDegrees = 0.0f;
	YrotationDegrees = 15.0f;
	ZrotationDegrees = 0.0f;

	// posicion al centro del escritorio, un poco elevada
	// para que no se hunda en el plano de la mesa
	positionXYZ = glm::vec3(0.0f, 0.02f, 2.0f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// color plano rojo uniforme para la tarjeta de adentro,
	// como el plastico de una credencial real
	SetShaderColor(0.75f, 0.08f, 0.10f, 1.0f);
	// material glossy para que la luz que le cae se note
	// con un reflejo especular marcado
	SetShaderMaterial(g_TagTarjeta);

	// dibujar la tarjeta interior
	m_basicMeshes->DrawBoxMesh();

	/******************************************************************/
	/*** ESTUCHE TRANSPARENTE - caja plana que envuelve la tarjeta  ***/
	/******************************************************************/
	// escala de 1.2 x 0.06 x 1.8, un poco mas grande que la
	// tarjeta para que la cubra completa como el portagafete real
	scaleXYZ = glm::vec3(1.2f, 0.06f, 1.8f);

	// la misma rotacion de la tarjeta para que quede alineado
	XrotationDegrees = 0.0f;
	YrotationDegrees = 15.0f;
	ZrotationDegrees = 0.0f;

	// misma posicion de la tarjeta, el estuche la envuelve
	positionXYZ = glm::vec3(0.0f, 0.04f, 2.0f);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// blanco azulado con alfa bajo para simular el plastico
	// transparente, el blending activado en RenderScene deja
	// ver la tarjeta roja a traves del estuche
	SetShaderColor(0.95f, 0.97f, 1.0f, g_AlfaEstucheTarjeta);
	// material brillante de vinilo transparente para el estuche
	SetShaderMaterial(g_TagEstuche);

	// dibujar el estuche transparente
	m_basicMeshes->DrawBoxMesh();
}
