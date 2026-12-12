// Preserve Yocto's window color-space setting without patching packaged GLFW.
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3native.h>
#import <Cocoa/Cocoa.h>

void yocto_set_glfw_srgb(GLFWwindow* window) {
  [(NSWindow*)glfwGetCocoaWindow(window) setColorSpace:[NSColorSpace sRGBColorSpace]];
}
