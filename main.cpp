#include <iostream>
#include <raylib.h>
#include <cstring>
#include <string>
#include <fstream>
#include <vector>

struct timer {
	uint8_t value = 0;
	void update() {
		if (value > 0) {
			value--;
		}
	}
};

struct chip8 {

	chip8() {
		PC = 0x200; // Program counter starts at 0x200 because the first intepreter used the first 512 bytes (0x000 to 0x1FF) for the interpreter itself, so programs start at 0x200
		I = 0; // Index register starts at 0

		// load fontset into memory (each character is 5 bytes)
		uint8_t fontset[80] = {
			0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
			0x20, 0x60, 0x20, 0x20, 0x70, // 1
			0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
			0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
			0x90, 0x90, 0xF0, 0x10, 0x10, // 4
			0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
			0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
			0xF0, 0x10, 0x20, 0x40, 0x40, // 7
			0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
			0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
			0xF0, 0x90, 0xF0, 0x90, 0x90, // A
			0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
			0xF0, 0x80, 0x80, 0x80, 0xF0, // C
			0xE0, 0x90, 0x90, 0x90, 0xE0, // D
			0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
			0xF0, 0x80, 0xF0, 0x80, 0x80  // F
		};

		memset(V, 0, sizeof(V)); // Clear garbage left in registers
		memset(memory, 0, sizeof(memory)); // Clear garbage left in memory
		operate(0x00E0); // Run the clear screen operation to reset VRAM/Frame Buffer.

		for (int i = 0; i < 80; i++) {
			memory[i] = fontset[i]; // Load fontset into memory starting at 0x000
		}
	}

	bool loadROM(const std::string& location) {
		PC = 0x200; // Program counter starts at 0x200 because the first intepreter used the first 512 bytes (0x000 to 0x1FF) for the interpreter itself, so programs start at 0x200
		I = 0; // Index register starts at 0

		// load fontset into memory (each character is 5 bytes)
		uint8_t fontset[80] = {
			0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
			0x20, 0x60, 0x20, 0x20, 0x70, // 1
			0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
			0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
			0x90, 0x90, 0xF0, 0x10, 0x10, // 4
			0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
			0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
			0xF0, 0x10, 0x20, 0x40, 0x40, // 7
			0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
			0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
			0xF0, 0x90, 0xF0, 0x90, 0x90, // A
			0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
			0xF0, 0x80, 0x80, 0x80, 0xF0, // C
			0xE0, 0x90, 0x90, 0x90, 0xE0, // D
			0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
			0xF0, 0x80, 0xF0, 0x80, 0x80  // F
		};

		memset(V, 0, sizeof(V)); // Clear garbage left in registers
		memset(memory, 0, sizeof(memory)); // Clear garbage left in memory
		operate(0x00E0); // Run the clear screen operation to reset VRAM/Frame Buffer.

		for (int i = 0; i < 80; i++) {
			memory[i] = fontset[i]; // Load fontset into memory starting at 0x000
		}

		std::ifstream file(location, std::ios::binary | std::ios::ate);

		if (!file.is_open()) {
			std::cerr << "[ERROR] Could not open ROM: " << location << std::endl;
			return false;
		}

		std::streampos size = file.tellg();
		const int maxSize = 4096 - 0x200; // First 512 bytes are used for intepreter

		if (size > maxSize) {
			std::cerr << "[ERROR] ROM file is too large. Maximum size is " << maxSize << " bytes." << std::endl;
		}


		file.seekg(0, std::ios::beg);

		// Store ROM into buffer
		std::vector<char> buffer(size);
		file.read(buffer.data(), size);
		file.close();


		// Load ROM into memory
		for (int i = 0; i < size; i++) {
			memory[0x200 + i] = static_cast<uint8_t>(buffer[i]);
		}

		std::cout << "Successfully loaded ROM into memory!";

		return true;
	}

	// Run a single cycle (FETCH/DECODE/EXECUTE) at the current PC.
	void cycle() {
		if (PC > 0xFFFE || PC < 0x200) { // Our opcodes are 2 bytes, so check if the PC is above 0xFFFE, as at that point, it will always go higher than 0xFFFF (the size of our memory), or if it's reading our interpreter memory.
			fatalError = true;
			std::cerr << "[FATAL ERROR] PC reached outside possible bounds! (0x200 -> 0xFFFE). PC: 0x" << std::hex << PC << std::endl;
			return;
		}

		uint16_t opcode = (memory[PC] << 8) | memory[PC + 1]; // Fetch opcode (2 bytes); shift the first byte left by 8 bits to make room for the second part of the opcode.
		PC += 2; // Increment program counter by 2 to point to the next instruction
		operate(opcode); // Decode and execute opcode
	}

	void operate(uint16_t opcode) {
		uint16_t operation = opcode >> 12; // The first 4 bits of the opcode determine the type of instruction.
		uint8_t x = (opcode & 0x0F00) >> 8; // Extract the X value from the opcode (the second nibble). This will give us Vx (register at index x)
		uint8_t y = (opcode & 0x00F0) >> 4; // Extract the Y value from the opcode (the third nibble). This will give us Vy (register at index y)
		uint8_t n = opcode & 0x000F; // Extract the N value from the opcode (the fourth nibble). A 4 bit number often used for drawing sprites
		uint8_t nn = opcode & 0x00FF; // Extract the NN value from the opcode (the last two nibbles). An 8-bit immediate number
		uint8_t nnn = opcode & 0x0FFF; // Extract the NNN value from the opcode (the last three nibbles). A 12-bit immediate number, often used for memory addresses

		switch (operation) {

			case 0x0:
				if (nn == 0xE0) {
					memset(frameBuffer, 0, sizeof(frameBuffer)); // Clear the display
					shouldDraw = true; // Signal that we need to redraw the screen
				} 
				else if (nn == 0xEE) { // Return from a subroutine
					// Not implemented yet
				}
				break;
			case 0x1: // Jump to address NNN
				PC = opcode & 0x0FFF;
				break;
			case 0x6: // Set Vx to NN
				V[x] = nn;
				break;
			case 0x7: // Add NN to Vx
				V[x] += nn;
				break;
			case 0x8:
				switch (n) {
				case 0x0:
					V[x] = V[y];
					break;
				case 0x1:
					V[x] |= V[y];
					break;
				case 0x2:
					V[x] &= V[y];
					break;
				case 0x3:
					V[x] ^= V[y];
				case 0x4:

					if (V[y] > (0xFF - V[x]))
					{
						V[0xF] = true;
					}
					else
					{
						V[0xF] = false;
					}
					V[x] += V[y];
					break;

				case 0x5:
					if (V[x] > V[y])
					{
						V[0xF] = true;
					}
					else
					{
						V[0xF] = false;
					}
					V[x] -= V[y];
					break;
				case 0x6:
					if (!newShift)
					{
						V[x] = V[y];
					}
					V[x] >>= 1;
					break;
				case 0x7:
					if (V[y] > V[x])
					{
						V[0xF] = true;
					}
					else
					{
						V[0xF] = false;
					}
					V[x] = V[y] - V[x];

					break;
				case 0xE:
					if (!newShift)
					{
						V[x] = V[y];
					}
					V[x] <<= 1;
					break;
				}


			case 0xA: // Set I to the address NNN
				I = nnn;
				break;
			case 0xD: // Draw a sprite at coordinate (Vx, Vy) with width 8 pixels and height N pixels
				
				V[0xF] = false; // Reset collided pixel flag

				for (int row = 0; row < n; row++) {
					uint8_t sprite = memory[I + row];

					for (int col = 0; col < 8; col++) {
						if ((sprite & (0x80 >> col)) != 0) {

							// Calculate screen pos and handle wrapping
							int x_pos = (V[x] + col) % 64;
							int y_pos = (V[y] + row) % 32;
							
							// Get real index in array
							int index = x_pos + (y_pos * 64);

							// If the pixel is already on, mark the collided pixel flag to true
							if (frameBuffer[index] == 1) {
								V[0xF] = true;
							}

							// Flip the pixel in the buffer
							frameBuffer[index] ^= 1;
						}
					}
				}

				shouldDraw = true;
				break;
			case 0xF:
				switch (nn) {
				case 0x07:
					V[x] = delayTimer.value;
					break;
				case 0x15:
					delayTimer.value = V[x];
					break;
				case 0x18:
					soundTimer.value = V[x];
					break;
				case 0x1E:
					I += V[x];
					if (I >= 0x1000)
					{
						V[0xF] = 1;
					}
					break;
				}
					break;
			default:
				if (fatalIfUnknownOp) {
					std::cout << "[FATAL ERROR] Unknown opcode: 0x" << std::hex << opcode << " at PC: 0x" << std::hex << PC - 2 << std::endl;
					fatalError = true;
				}
				break;
		}
	}

	void drawPixel(int x, int y) {
		bool on = frameBuffer[x + (y * 64)];
		DrawRectangle(x * (pixelSize + gridSize), y * (pixelSize + gridSize), pixelSize, pixelSize, on ? WHITE : BLACK);
	}

	uint8_t memory[4096]; // 4KB (4096 bytes) of memory with addresses from 0x000 to 0xFFF (0-4095)
	uint8_t V[16]; // General registers V0 to VF
	uint16_t PC; // Program counter
	uint16_t I; // Index register

	bool frameBuffer[64 * 32]; // Our pixels. Each pixel is defined as x + (y * height) and off or on.

	timer delayTimer;
	timer soundTimer;

	const int pixelSize = 15; // Each native pixel will be this many pixels on the screen
	int gridSize = 2; // Pixels between each native pixel.
	bool shouldDraw = false;
	bool fatalError = false;
	bool fatalIfUnknownOp = true;
	bool newShift = false; // Whether or not Vx should get set to Vy before shifting (opcodes 0x8XY6 (right shift) and 0x8XYE (left shift))
}emulatedProcessor;

const int cyclesPerUpdate = 8; // 540 Hz

int main() {
	float updateTimer = 0;

	while (true) {
		std::cout << "Enter in the ROM's file location: " << std::endl;
		std::string path;
		std::getline(std::cin, path);
		if (emulatedProcessor.loadROM(path)) {
			break;
		}
	}

	InitWindow(64 * (emulatedProcessor.pixelSize + emulatedProcessor.gridSize), 32 * ( emulatedProcessor.pixelSize + emulatedProcessor.gridSize), "CHIP-8 Emulator");
	SetTargetFPS(60); // Games expect to run at 60hz.

	while (!WindowShouldClose() && !emulatedProcessor.fatalError) {

		for (int i = 0; i < cyclesPerUpdate; i++)
		{
			emulatedProcessor.cycle();
			if (emulatedProcessor.fatalError)
			{
				break;
			}
		}
		// Update timers
		emulatedProcessor.delayTimer.update();
		emulatedProcessor.soundTimer.update();

		BeginDrawing();
		if (emulatedProcessor.shouldDraw) { // Only draw if the emulator signals that it needs to be redrawn
			emulatedProcessor.shouldDraw = false;
			ClearBackground(DARKGRAY);
			for (int x = 0; x < 64; x++) {
				for (int y = 0; y < 32; y++) {
					emulatedProcessor.drawPixel(x, y);
				}
			}
			std::cout << "Info: Draw" << std::endl;
		}
		EndDrawing();
	}

	if (emulatedProcessor.fatalError) {
		CloseWindow();
	}

	return 0;
}