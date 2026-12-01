#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <unordered_map>
#include <map>
#include <memory>
#include <span>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <imgui_internal.h>
#include <Controls.h>
#include <Inventory.h>
#include <Item.h>
#include <ItemCatalog.h>
#include <JoltEngine.h>
#include <LoggerWindow.h>
#include <MainMenu.h>
#include <MenuBar.h>
#include <Model.h>
#include <Objects.h>
#include <Player.h>
#include <PlayerWindow.h>
#include <Renderer.h>
#include <Scene.h>

enum States {
    MAINMENU,
    GAME,
    SETTINGS
};

int main() {
// Jolt Calls
    RegisterDefaultAllocator();
    Factory::sInstance = new Factory();
    RegisterTypes();
    TempAllocatorImpl temp_allocator(10 * 1024 * 1024);
    JobSystemThreadPool job_system(cMaxPhysicsJobs, cMaxPhysicsBarriers, thread::hardware_concurrency() - 1);
    const uint cMaxBodies = 1024;
    const uint cNumBodyMutexes = 0;
    const uint cMaxBodyPairs = 1024;
    const uint cMaxContactConstraints = 1024;
    BPLayerInterfaceImpl broad_phase_layer_interface;
    ObjectVsBroadPhaseLayerFilterImpl object_vs_broadphase_layer_filter;
    ObjectLayerPairFilterImpl object_vs_object_layer_filter;
    PhysicsSystem physics_system; // constructing Jolt Physics
	physics_system.Init(
        cMaxBodies, 
        cNumBodyMutexes, 
        cMaxBodyPairs, 
        cMaxContactConstraints, 
        broad_phase_layer_interface, 
        object_vs_broadphase_layer_filter, 
        object_vs_object_layer_filter
    );
    physics_system.SetGravity(JPH::Vec3(0.0f, 0.0f, -9.81f));
    MyBodyActivationListener body_activation_listener;
	physics_system.SetBodyActivationListener(&body_activation_listener);
    MyContactListener contact_listener;
	physics_system.SetContactListener(&contact_listener);
    BodyInterface &body_interface = physics_system.GetBodyInterface();
    BoxShapeSettings floor_shape_settings(JPH::Vec3(50.0f, 50.0f, 0.5f));
	floor_shape_settings.SetEmbedded();
    ShapeSettings::ShapeResult floor_shape_result = floor_shape_settings.Create();
	ShapeRefC floor_shape = floor_shape_result.Get(); 
    BodyCreationSettings floor_settings(
        floor_shape, 
        JPH::RVec3(50.0, 50.0, -0.5), 
        Quat::sIdentity(), 
        EMotionType::Static, 
        Layers::NON_MOVING);
	Body *floor = body_interface.CreateBody(floor_settings); // Note that if we run out of bodies this can return nullptr
	body_interface.AddBody(floor->GetID(), EActivation::DontActivate);
    // Now create a dynamic body to bounce on the floor
	// Note that this uses the shorthand version of creating and adding a body to the world
	BodyCreationSettings sphere_settings(new SphereShape(0.5f), JPH::RVec3(53.0, 50.0, 5.0), Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);
	BodyID sphere_id = body_interface.CreateAndAddBody(sphere_settings, EActivation::Activate);
    // body_interface.SetLinearVelocity(sphere_id, Vec3(0.0f, -5.0f, 0.0f));
    body_interface.SetLinearVelocity(
        sphere_id, JPH::Vec3::sZero()
    );
    const float cDeltaTime = 1.0f / 60.0f;
    physics_system.OptimizeBroadPhase();
    uint step = 0;
	// while (body_interface.IsActive(sphere_id))
	// {
	// 	// Next step
	// 	++step;

	// 	// Output current position and velocity of the sphere
	// 	RVec3 position = body_interface.GetCenterOfMassPosition(sphere_id);
	// 	Vec3 velocity = body_interface.GetLinearVelocity(sphere_id);
	// 	std::cout << "Step " << step << ": Position = (" << position.GetX() << ", " << position.GetY() << ", " << position.GetZ() << "), Velocity = (" << velocity.GetX() << ", " << velocity.GetY() << ", " << velocity.GetZ() << ")" << std::endl;

	// 	// If you take larger steps than 1 / 60th of a second you need to do multiple collision steps in order to keep the simulation stable. Do 1 collision step per 1 / 60th of a second (round up).
	// 	const int cCollisionSteps = 1;

	// 	// Step the world
	// 	physics_system.Update(cDeltaTime, cCollisionSteps, &temp_allocator, &job_system);
	// }
	
float physicsAccumulator = 0.0f;
// Main calls
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
    GLFWwindow* window = glfwCreateWindow(800, 600, "MyGame", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGL(glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    glfwSwapInterval(1);
    // ImGui initialization
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
    double previousTime = glfwGetTime();
    bool gameQuit = false;
    MainMenu mainmenu;
    States gameState = States::MAINMENU;
    // Item Catalog Loading
    ItemCatalog catalog;
    catalog.load(ReDox_ITEMS_PATH);
    std::vector<Item> startingItems;
    startingItems.reserve(catalog.definitions().size());
    for (const auto& [id, definition] : catalog.definitions()) {
        Item item{};
        item.itemID = id;
        item.name = definition.name;
        item.thumbnail = definition.thumbnail;
        item.itemWeight = definition.weight;
        item.maxStackSize = definition.maxStackSize;
        item.itemDescription = definition.description;
        item.stackSize = 1;  // Give the player one of each catalog item.
        startingItems.push_back(item);
    }
    
    Renderer renderer;
    if (!renderer.initialize()) {
        std::cerr << "Renderer initialization failed\n";
        renderer.cleanup();
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    LoggerWindow loggerWindow(20.0f, 20.0f, 260.0f, 120.0f);
    // Scene Initiialization
    Scene scene;
    scene.setStartingItems(startingItems);
    scene.initializeContainers(4, ReDox_CRATE_PATH);
    scene.initFloorBody(body_interface);
    scene.initContainerBodies(body_interface);
///////// JOLT TEST //////////
    // Container joltContainer(
    //     glm::vec3(53.0, 50.0, 0.0),
    //     12,
    //     ReDox_CRATE_PATH
    // );
    // const AABB crateBounds = joltContainer.model().getWorldAABB(
    //     joltContainer.model().modelBounds(),
    //     joltContainer.modelTransform()
    // );

    // const glm::vec3 center = crateBounds.getCenter();
    // const glm::vec3 halfExtents = crateBounds.getExtents();
    // JPH::BodyCreationSettings crateSettings(
    //     new JPH::BoxShape(JPH::Vec3(
    //         halfExtents.x, halfExtents.y, halfExtents.z
    //     )),
    //     JPH::RVec3(center.x, center.y, center.z),
    //     JPH::Quat::sIdentity(),
    //     JPH::EMotionType::Static,
    //     Layers::NON_MOVING
    // );

    // const JPH::BodyID crateBodyID =
    //     body_interface.CreateAndAddBody(
    //         crateSettings,
    //         JPH::EActivation::DontActivate
    //     );
    // Container first = scene.getContainers()[0];
    // glm::vec3 spherePosition(scene.getContainers()[0]->modelOrigin());
    body_interface.SetPosition(
        sphere_id,
        JPH::RVec3(
            scene.sceneSize().x / 2 + 2.0f, 
            scene.sceneSize().y / 2 + 2.0f, 
            scene.sceneSize().z + 10.0f),
        // JPH::RVec3(53.0f, 50.0f, 10.0f),
        JPH::EActivation::Activate
    );
    // Player initiallization
    glm::vec3 spawnPoint = glm::vec3(scene.sceneSize().x / 2, scene.sceneSize().y / 2, 0.0f);
    Player player(
        spawnPoint, 
        std::size_t(20),
        ReDox_MODEL_PATH,
        startingItems
    );
    PlayerWindow playerWindow;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        if (glfwWindowShouldClose(window))
            break;
        if (gameQuit) {
            break;
        } 
        const double now = glfwGetTime();
        // Limit jumps after a pause or a window drag.
        const float deltaTime = glm::clamp(static_cast<float>(now - previousTime), 0.0f, 0.1f);
        previousTime = now;
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0) {
            glfwWaitEvents();
            previousTime = glfwGetTime();
            continue;
        } 
        // ImGui frame setup
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame(); 
        //Main Menu 
        if (gameState == States::MAINMENU) {
            mainmenu.draw();
            if (mainmenu.gameStart()) {
                gameState = States::GAME;
            }
            gameQuit = mainmenu.returnQuit();
        }
        // Game Loop
        else if (gameState == States::GAME) {

            constexpr float physicsStep = 1.0f / 60.0f;
            physicsAccumulator += deltaTime;

            while (physicsAccumulator >= physicsStep) {
                physics_system.Update(
                    physicsStep, 1, &temp_allocator, &job_system
                );
                physicsAccumulator -= physicsStep;
            }

            //Menu Bar
            MenuBar menubar;
            ImGui::Text("Hello, world!");
            menubar.menuBar(window);
            if (ImGui::BeginViewportSideBar("StatusBar", nullptr, ImGuiDir_Down, 60.0f, ImGuiWindowFlags_NoDecoration)) {
                ImGui::Text("Application Status: Ready");
                ImGui::Text("Keyboard captured: %s",
                    io.WantCaptureKeyboard ? "yes" : "no");
                ImGui::End();
            }
            if (ImGui::BeginViewportSideBar("Controls", nullptr, ImGuiDir_Up, 40.0f, ImGuiWindowFlags_NoDecoration)) {
                ImGui::Text("Simulation Controls.");
                ImGui::SameLine();
                if (ImGui::Button("Open")) { 
                    loggerWindow.addMessage("You Clicked Open!");
                }
                ImGui::SameLine();
                if (ImGui::Button("Save")) {  
                    loggerWindow.addMessage("You Clicked Save!");
                }
                ImGui::End();
            }
            // Framebuffer pixels also handle Retina displays and monitor changes.
            glViewport(0, 0, width, height);

            const glm::vec3 previousPosition = player.position(); // Saving player position
            
            if (!io.WantCaptureKeyboard) {
                player.updateControls(window, deltaTime);
                if (scene.collisionDetection(player)) {
                    loggerWindow.addMessage("COLLISION");
                    scene.resolveCollision(player, previousPosition);
                }
            }
            
            // Inventory Window
            if (!io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_I, false)) {
                player.invOpen = !player.invOpen;
            }
            if (player.invOpen) {
                // playerWindow.playerWindow(player);
                std::optional<std::size_t>  clickedSlot = playerWindow.playerWindow(player);
                if (clickedSlot) {
                    const std::string message =
                        "Clicked slot: " + std::to_string(*clickedSlot);
                    loggerWindow.addMessage(message);                    
                    scene.playerItemTransfer(player, clickedSlot);
                }

            }
            const glm::mat4 view = player.viewMatrix();
            const glm::mat4 projection = glm::perspective(
                glm::radians(45.0f), 
                static_cast<float>(width) / height, 
                0.1f, 
                100.0f);
            scene.beginFrame(renderer, player, width, height);
            scene.draw(renderer, player);

            const JPH::RVec3 position =
            body_interface.GetCenterOfMassPosition(sphere_id);

            renderer.drawParticle(
                glm::vec3(
                    static_cast<float>(position.GetX()),
                    static_cast<float>(position.GetY()),
                    static_cast<float>(position.GetZ())
                ),
                0.5f,
                glm::vec3(1.0f, 0.3f, 0.1f)
            );

            // Clicking on Chest; Opening Window
            if (!io.WantCaptureMouse && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                ImVec2 mousePos = ImGui::GetMousePos();
                glm::vec3 rayOrigin = glm::vec3(glm::inverse(view)[3]);
                int windowWidth = 0;
                int windowHeight = 0;
                glfwGetWindowSize(window, &windowWidth, &windowHeight);
                glm::vec3 rayDirection = player.GetRayFromMouse(
                    mousePos.x, mousePos.y, windowWidth, 
                    windowHeight, view, projection
                );
                scene.objectHit(rayOrigin, rayDirection);
            }

            
            scene.containerWindow(player);
            // renderer.drawModel(
            //     joltContainer.model(),
            //     joltContainer.modelTransform(),
            //     glm::vec3(1.0f)
            // );
            loggerWindow.draw();
        }

        

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }
    player.cleanup();
    playerWindow.playerWindowCleanup();
    scene.sceneCleanup();
    renderer.cleanup();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
// Jolt Shutdown
    scene.cleanupPhysics(body_interface);
    // Remove the sphere from the physics system. Note that the sphere itself keeps all of its state and can be re-added at any time.
	body_interface.RemoveBody(sphere_id);
	// Destroy the sphere. After this the sphere ID is no longer valid.
	body_interface.DestroyBody(sphere_id);
	// Remove and destroy the floor
	// body_interface.RemoveBody(floor->GetID());
	// body_interface.DestroyBody(floor->GetID());
	// Unregisters all types with the factory and cleans up the default material
	UnregisterTypes();
    // Destroy the factory
	delete Factory::sInstance;
	Factory::sInstance = nullptr;

    return 0;
}
