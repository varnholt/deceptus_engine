#pragma once

// How do I convert pixels to meters?
//
// Suppose you have a sprite for a character that is 100x100 pixels. You
// decide to use a scaling factor that is 0.01. This will make the character
// physics box 1m x 1m. So go make a physics box that is 1x1. Now suppose
// the character starts out at pixel coordinate (345,679). So position the
// physics box at (3.45,6.79). Now simulate the physics world. Suppose the
// character physics box moves to (2.31,4.98), so move your character sprite
// to pixel coordinates (231,498). Now the only tricky part is choosing a
// scaling factor. This really depends on your game. You should try to get
// your moving objects in the range 0.1 - 10 meters, with 1 meter being the
// spot.

#define GAME_NAME "deceptus"

constexpr auto PPM = 64.0f;         // pixels per meter
constexpr auto MPP = (1.0f / PPM);  // meters per pixel
constexpr auto TPM = 2.0f;          // tiles per meter
constexpr auto MPT = 0.5f;          // meters per tile

constexpr auto PIXELS_PER_TILE = 32;
constexpr auto PIXELS_PER_HALF_TILE = PIXELS_PER_TILE / 2;
constexpr auto PIXELS_PER_PHYSICS_TILE = 8;  // each tile is 8x8 px

constexpr auto DIFF_PLAYER_TILE_TO_PHYSICS_PX = 20;  // 20

constexpr auto PLAYER_ANIMATION_CYCLES = 8;
constexpr auto PLAYER_TILES_WIDTH_PX = 32;
constexpr auto PLAYER_TILES_HEIGHT_PX = 64;
constexpr auto PLAYER_ACTUAL_WIDTH_PX = 27;   // the actual width can be smaller than the tile width
constexpr auto PLAYER_ACTUAL_HEIGHT_PX = 43;  // the actual height can be smaller than the tile height

constexpr auto FACTOR_DEG_TO_RAD = 0.0174532925199432957f;
constexpr auto FACTOR_RAD_TO_DEG = 57.295779513082320876f;

constexpr auto CHUNK_SHIFT_X{9};  // for px position to chunk position division (/ 512)
constexpr auto CHUNK_SHIFT_Y{9};
constexpr auto CHUNK_ALLOWED_DELTA_X{3};
constexpr auto CHUNK_ALLOWED_DELTA_Y{3};

// configured timestep is 1/35
// frame update timestep is 1/60
// causes an error
//   pixel pos: 2808.000000, 8739.437500
//   pixel pos: 2808.000000, 8740.535156
// 8739.437500 - 8740.535156 = 1.097656
// 1 / 1.097656 => 0.91103223596463737272879663574016
constexpr auto TIMESTEP_ERROR = 0.91192227210220912883854305376065f;

/// \brief reasons that transition the player into dead state.
enum class DeathReason
{
   Invalid,
   Laser,
   OutOfHealth,
   Smashed,
   TooFast,
   TouchesDeadly,
};

/// \brief level mechanism serialization version selector.
enum class MechanismVersion
{
   Version1,
   Version2
};

// [50]
// [  ]
// [..] foreground layers in front of the player
// [  ]
// [21]
//
// [20] player
//
// [19]
// [..] foreground layers behind the player
// [16]
//
// [15]
// [..] background layers
// [03]
//
// [02]
// [..] parallax layers
// [00]
/// \brief render-depth bands used for layer and entity sorting.
enum class ZDepth
{
   BackgroundMin = 0,
   BackgroundMax = 15,

   ForegroundMin = 16,
   ForegroundMax = 50,

   Player = 20
};

/// \brief directional bit flags used by moving and sensing logic.
enum class Alignment
{
   PointsNowhere = 0x00,
   PointsDown = 0x01,
   PointsUp = 0x02,
   PointsRight = 0x04,
   PointsLeft = 0x08,
};

/// \brief display-mode bit flags that describe active ui and rendering overlays.
enum class Display
{
   Invalid = 0x00,
   Game = 0x01,
   MainMenu = 0x02,
   IngameMenu = 0x04,
   Debug = 0x08,
   Modal = 0x10,
   ScreenTransition = 0x20,
   CameraPanorama = 0x40,
   ReplayRecording = 0x80,
   ReplayPlaying = 0x100,
   InfoLayer = 0x200,
   CutsceneActive = 0x400,  //!< set while a scripted cutscene is running; blocks pause menu and inventory use
   Demo = 0x800,            //!< set while an attract-mode demo replays a recorded session from the idle menu
};

/// \brief high-level runtime state of the game loop.
enum class ExecutionMode
{
   NotRunning,
   Running,
   Paused,
};

/// \brief abstract menu control actions.
enum class MenuAction
{
   Confirm,
   Cancel,
   MoveUp,
   MoveDown,
   Decrease,
   Increase,
};

/// \brief abstract gameplay actions triggered by control mapping.
enum class PlayerAction
{
   None,
   Jump,
   Action,
   Shoot,
   Inventory,
   EnterDoor,
   MoveLeft,
   MoveRight,
   Crouch,
   DropPlatform,
   LookAround,
   DoubleJump,
   Swim,
   DashLeft,
   DashRight,
   WallJump,
};

/// \brief abstract inventory and pause-menu actions.
enum class InvetoryAction
{
   ShowMap,
   Pause,
   Confirm,
   Cancel,
   PreviousPage,
   NextPage,
   MoveUp,
   MoveDown,
   MoveRight,
   MoveLeft,
};

/// \brief camera look-state flags for free-look behavior.
enum class Look
{
   Inactive = 0x00,
   Active = 0x01,
   Up = 0x02,
   Down = 0x04,
   Left = 0x08,
   Right = 0x10,
};

/// \brief bitmask of raw gameplay keys currently pressed.
enum KeyPressed
{
   KeyPressedUp = 0x01,
   KeyPressedDown = 0x02,
   KeyPressedLeft = 0x04,
   KeyPressedRight = 0x08,
   KeyPressedJump = 0x10,
   KeyPressedSlot1 = 0x20,
   KeyPressedSlot2 = 0x40,
   KeyPressedLook = 0x80,
   KeyPressedAction = 0x100,
   KeyPressedInventory = 0x200,
   KeyPressedPogo = 0x400,
};

/// \brief runtime type ids assigned to physics fixtures and mechanisms.
enum ObjectType
{
   ObjectTypeInvalid,               //  0
   ObjectTypeBouncer,               //  1
   ObjectTypeBubbleCube,            //  2
   ObjectTypeCollapsingPlatform,    //  3
   ObjectTypeConveyorBelt,          //  4
   ObjectTypeCrusher,               //  5
   ObjectTypeDeadly,                //  6
   ObjectTypeDeathBlock,            //  7
   ObjectTypeDoor,                  //  8
   ObjectTypeEnemy,                 //  9
   ObjectTypeMoveableBox,           // 10
   ObjectTypeMovingPlatform,        // 11
   ObjectTypePlayer,                // 12
   ObjectTypePlayerFootSensor,      // 13
   ObjectTypePlayerHeadSensor,      // 14
   ObjectTypePlayerLeftArmSensor,   // 15
   ObjectTypePlayerRightArmSensor,  // 16
   ObjectTypeProjectile,            // 17
   ObjectTypeSolid,                 // 18
   ObjectTypeSolidOneWay,           // 19
   ObjectTypeObstacle,              // 20
};

/// \brief box2d category bits used for collision filtering.
enum EntityCategory
{
   CategoryBoundary = 0x01,
   CategoryFriendly = 0x02,
   CategoryEnemyWalkThrough = 0x04,
   CategoryEnemyCollideWith = 0x08,
   CategoryMoveableBox = 0x10,
   CategoryNoCastShadow = 0x20,
};

/// \brief screen anchor positions for message-box placement.
enum class MessageBoxLocation
{
   Invalid = 0,
   TopLeft,
   TopCenter,
   TopRight,
   MiddleLeft,
   MiddleCenter,
   MiddleRight,
   BottomLeft,
   BottomCenter,
   BottomRight,
};

/// \brief which edge of a message box an avatar image is overlaid on.
enum class MessageBoxAvatarSide
{
   Left,
   Right,
};

/// \brief supported weapon archetypes.
enum class WeaponType
{
   None = 0,
   Bow = 1,
   Gun = 2,
   Sword = 3,
   Harpoon = 4,
};

// this enum should be removed
/// \brief legacy atmosphere tile ids used by water rendering logic.
enum AtmosphereTile  // 16 cols per row
{
   AtmosphereTileWaterFull = 48,
   AtmosphereTileWaterTop,
   AtmosphereTileWaterBottom,
   AtmosphereTileWaterLeft,
   AtmosphereTileWaterRight,
   AtmosphereTileWaterCornerTopRight,
   AtmosphereTileWaterCornerBottomRight,
   AtmosphereTileWaterCornerBottomLeft,
   AtmosphereTileWaterCornerTopLeft,

   AtmosphereTileInvalid = 1024,
};

/// \brief tilemap pass type for color or normal rendering.
enum class DrawMode
{
   ColorMap,
   NormalMap
};

/// \brief horizontal edge side markers.
enum class Edge
{
   None,
   Left,
   Right
};

/// \brief dash direction state.
enum class Dash
{
   None,
   Left,
   Right
};

// it might make more sense to remove game related stuff here and use a simple uint32_t _id
/// \brief callback ids used by global callback map registration.
enum class CallbackType
{
   EndGame,
   NextLevel,
   LoadLevel
};

/// \brief polygon winding order.
enum class Winding
{
   Clockwise,
   CounterClockwise
};

/// \brief level loading variants.
enum class LoadingMode
{
   Standard,
   Clean,
};

/// \brief policy for updating positional audio volumes.
enum class AudioUpdateBehavior
{
   AlwaysOn,
   RangeBased,
   RoomBased,
};
