#pragma once

#include "menuscreen.h"

#include "game/constants.h"

#include <SFML/Graphics.hpp>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/// \brief controls screen with device selection and per-device input binding assignment.
///
/// lists keyboard as the first entry followed by all currently connected SDL controllers.
/// selecting an entry loads the corresponding input profile and shows an inline assignment
/// table where each action can be rebound. pressing back saves the bindings and returns
/// to the device list.
class MenuScreenControls : public MenuScreen
{
public:
   /// \brief identifies whether keyboard or controller bindings are being edited.
   enum class DeviceMode
   {
      Keyboard,    //!< editing keyboard key assignments; Enter captures a key
      Controller,  //!< editing controller button assignments; Enter or Y captures a button
   };

   /// \brief initializes font, text, and highlight shapes; loads the controls PSD.
   MenuScreenControls();

   /// \brief draws the active view on top of the PSD background layers.
   /// \param window render target receiving the screen output.
   /// \param states render states forwarded to draw calls.
   void draw(sf::RenderTarget& window, sf::RenderStates states) override;

   /// \brief updates prompt layer visibility after the PSD finishes loading.
   void loadingFinished() override;

   /// \brief resets to device selection and rebuilds the device list on each show.
   void showEvent() override;

   /// \brief polls controller button transitions when waiting for a button assignment.
   /// \param dt frame delta time.
   void update(const sf::Time& dt) override;

   /// \brief routes navigation and assignment keys to the active view.
   /// \param key key that was pressed.
   void keyboardKeyPressed(sf::Keyboard::Key key) override;

   /// \brief starts controller button assignment for the selected action in the assignment view.
   void controllerButtonY() override;

   /// \brief updates button prompt layer visibility based on the current input device.
   void updateLayers();

   /// \brief moves the cursor to a row of the action list, e.g. the one under the mouse pointer.
   /// \param action_row_index the row to move to; read-only controller rows are not selected.
   void highlight(int32_t action_row_index);

protected:
   std::vector<MenuPointerArea> pointerAreas() override;

private:
   /// \brief identifies the interaction state within the assignment view.
   enum class AssignmentState
   {
      Idle,              //!< browsing the action list
      WaitingForKey,     //!< next key press is captured as a new binding
      WaitingForButton,  //!< next non-dpad controller button press is captured
   };

   /// \brief one entry in the device list (keyboard or a specific controller).
   struct DeviceEntry
   {
      std::string display_name;  //!< shown in the list (e.g. "Keyboard", "Xbox Controller")
      std::string guid;          //!< empty for keyboard; SDL GUID hex string for controllers
      int32_t joystick_id = -1;  //!< -1 for keyboard; SDL joystick id for controllers
   };

   /// \brief rebuilds _device_entries from the current controller integration state.
   void rebuildDeviceList();

   /// \brief loads bindings for the device at the given index in the device list.
   /// \param index index into _device_entries.
   void loadDevice(int32_t index);

   /// \brief cycles the active device by direction (-1 or +1) and reloads its bindings.
   /// \param direction -1 for previous device, +1 for next device.
   void cycleDevice(int32_t direction);

   /// \brief moves cursor up one row in the active view.
   void up();

   /// \brief moves cursor down one row in the active view.
   void down();

   /// \brief confirms the current selection in the active view.
   void select();

   /// \brief goes back: saves bindings when in assignment view, returns to options from device selection.
   void back();

   /// \brief copies default bindings for the current device mode and saves to disk.
   void resetDefaults();

   /// \brief assigns the given key to the pending action and returns to idle state.
   /// \param key keyboard key to bind.
   void completeKeyAssignment(sf::Keyboard::Key key);

   /// \brief assigns the given SDL button to the pending action and returns to idle state.
   /// \param sdl_button SDL gamepad button index to bind.
   void completeButtonAssignment(int32_t sdl_button);

   /// \brief returns the binding shown in the second column for the given action.
   /// \param action action to read the binding of.
   /// \return key or button name, the read-only label for the actions a controller wires to its sticks, or "--" when unbound.
   std::string bindingName(KeyPressed action) const;

   std::unique_ptr<sf::Text> _text;       //!< reused per draw call for all labels and table cells
#ifdef DECEPTUS_VRSFML
   sf::RectangleShape _cursor_highlight{sf::RectangleShape::Data{.size = {0.0f, 0.0f}}};  //!< highlight rect drawn behind the selected row
#else
   sf::RectangleShape _cursor_highlight;  //!< highlight rect drawn behind the selected row
#endif

   std::unique_ptr<sf::Text> _text_setkey_button;
   std::unique_ptr<sf::Text> _text_defaults_button;
   std::unique_ptr<sf::Text> _text_back_button;
   std::unique_ptr<sf::Text> _text_device_name;  //!< name of the device the bindings belong to, drawn below the controller artwork
   std::unique_ptr<sf::Text> _text_prompt;       //!< line below the two windows: a hint while idle, a call to press something while assigning

   sf::FloatRect _row_binding_base_rect;  //!< reference rect for the binding column at row 0
   sf::FloatRect _row_list_rect;          //!< area the psd reserved for the action list
   float _cursor_highlight_x = 0.0f;      //!< left edge of the key window, where the row highlight starts
   float _row_x_offset = 0.0f;            //!< shifts the list to the middle of the screen while the controller pane is hidden

   // device selection state
   std::vector<DeviceEntry> _device_entries;
   int32_t _device_row_index = 0;  //!< selected row in the device list

   // input assignment state
   AssignmentState _assignment_state = AssignmentState::Idle;
   int32_t _action_row_index = 0;                         //!< row of the action list the cursor is on, 0..num_actions-1
   KeyPressed _pending_action = KeyPressedUp;             //!< action being reassigned while not Idle
   std::vector<bool> _previous_controller_button_values;  //!< previous-frame button states for edge detection
   DeviceMode _device_mode = DeviceMode::Keyboard;        //!< current device being configured
   std::string _device_name{"Keyboard"};                  //!< display name shown in the assignment view title
};
