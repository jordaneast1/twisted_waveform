#include "plugin.hpp"
#include "OledBuffer.hpp"
#include "OledScreen.h"
#include "PanelLayout.hpp"
#include "SharedDSP.h"

/*
Twist Eurorack: the same instrument as ../../vcv, behind the front panel of the
eurorack hardware (../../daisy/panel_eurorack.cpp). It has the 14 knobs, 5
buttons and 11 jacks, but only three LEDs and an upright 128x64 OLED.

All of the DSP lives in ../../shared. What the OLED shows is drawn by
../../eurorack_ui/OledScreen.cpp. This file is only the VCV front panel.

res/Panel.svg and PanelLayout.hpp are generated together by
../../tools/gen_panel_eurorack.py.
*/

using shared::SharedDSP;

struct TwistEurorack : Module {
	enum ParamId {
		PRIN_COARSE_PARAM,
		PRIN_FINE_PARAM,
		PRIN_FM_PARAM,
		PRIN_CV_ATTEN_PARAM,
		MORPH_PARAM,
		MORPH_ATTEN_PARAM,
		WARP_PARAM,
		WARP_ATTEN_PARAM,
		MOD_COARSE_PARAM,
		MOD_FINE_PARAM,
		MOD_FM_PARAM,
		MOD_CV_ATTEN_PARAM,
		MOD_INDEX_PARAM,
		MOD_INDEX_ATTEN_PARAM,
		TIMBRE_GREEN_PARAM,
		TIMBRE_RED_PARAM,
		RANGE_PARAM,
		SHAPE_PARAM,
		MOD_TYPE_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		PRIN_CV_INPUT,
		PRIN_FM_INPUT,
		MORPH_CV_INPUT,
		WARP_CV_INPUT,
		MOD_CV_INPUT,
		MOD_FM_INPUT,
		MOD_INDEX_CV_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		MOD_CV_OUTPUT,
		MOD_AUDIO_OUTPUT,
		PRIN_OUTPUT_1,
		PRIN_OUTPUT_2,
		OUTPUTS_LEN
	};
	enum LightId {
		MORPH_GREEN_LIGHT,
		MORPH_RED_LIGHT,
		MOD_OSC_LIGHT,
		LIGHTS_LEN
	};

	SharedDSP instrument;

	// The latest knobs and jacks, for the OLED to read.
	SharedDSP::Controls controls;
	eurorack::Scope scope;

	// Set by the menu, and handed to the instrument by the audio thread.
	SharedDSP::Tone tone;

	dsp::BooleanTrigger buttonTriggers[SharedDSP::BUTTON_LAST];
	dsp::ClockDivider lightDivider;

	TwistEurorack() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		// 27.5 Hz to 7040 Hz, exactly eight octaves, as on the original.
		configParam(PRIN_COARSE_PARAM, 0.f, 1.f, 0.5f, "Principal frequency", " Hz", 256.f, 27.5f);
		configParam(PRIN_FINE_PARAM, -1.f, 1.f, 0.f, "Principal fine tune", " cents", 0.f, 150.f);
		configParam(PRIN_FM_PARAM, 0.f, 1.f, 0.f, "Principal FM depth", "%", 0.f, 100.f);
		// Documented preset value: full, so the CV input is 1 V/oct out of the box.
		configParam(PRIN_CV_ATTEN_PARAM, -1.f, 1.f, 1.f, "Principal pitch CV amount", "%", 0.f, 100.f);

		configParam(MORPH_PARAM, 0.f, 1.f, 0.f, "Morph", "%", 0.f, 100.f);
		configParam(MORPH_ATTEN_PARAM, -1.f, 1.f, 0.f, "Morph CV amount", "%", 0.f, 100.f);
		configParam(WARP_PARAM, 0.f, 1.f, 0.f, "Warp", "%", 0.f, 100.f);
		configParam(WARP_ATTEN_PARAM, -1.f, 1.f, 0.f, "Warp CV amount", "%", 0.f, 100.f);

		configParam(MOD_COARSE_PARAM, 0.f, 1.f, 0.5f, "Modulation frequency");
		configParam(MOD_FINE_PARAM, -1.f, 1.f, 0.f, "Modulation fine tune", " cents", 0.f, 200.f);
		configParam(MOD_FM_PARAM, 0.f, 1.f, 0.f, "Modulation FM depth", "%", 0.f, 100.f);
		configParam(MOD_CV_ATTEN_PARAM, -1.f, 1.f, 1.f, "Modulation pitch CV amount", "%", 0.f, 100.f);

		configParam(MOD_INDEX_PARAM, 0.f, 1.f, 0.f, "Modulation index", "%", 0.f, 100.f);
		configParam(MOD_INDEX_ATTEN_PARAM, -1.f, 1.f, 0.f, "Modulation index CV amount", "%", 0.f, 100.f);

		configButton(TIMBRE_GREEN_PARAM, "Green wavetable");
		configButton(TIMBRE_RED_PARAM, "Red wavetable");
		configButton(RANGE_PARAM, "Modulation oscillator range");
		configButton(SHAPE_PARAM, "Modulation oscillator shape");
		configButton(MOD_TYPE_PARAM, "Modulation destinations");

		configInput(PRIN_CV_INPUT, "Principal pitch (1V/oct)");
		configInput(PRIN_FM_INPUT, "Principal FM");
		configInput(MORPH_CV_INPUT, "Morph CV");
		configInput(WARP_CV_INPUT, "Warp CV");
		configInput(MOD_CV_INPUT, "Modulation pitch (1V/oct)");
		configInput(MOD_FM_INPUT, "Modulation FM");
		configInput(MOD_INDEX_CV_INPUT, "Modulation index CV");

		configOutput(MOD_CV_OUTPUT, "Modulation oscillator CV");
		configOutput(MOD_AUDIO_OUTPUT, "Modulation oscillator audio");
		configOutput(PRIN_OUTPUT_1, "Principal");
		configOutput(PRIN_OUTPUT_2, "Principal");

		lightDivider.setDivision(64);
		instrument.Init(APP->engine->getSampleRate());
		scope.Init(APP->engine->getSampleRate());
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override {
		instrument.Init(e.sampleRate);
		scope.Init(e.sampleRate);
	}

	void process(const ProcessArgs& args) override {
		pressButton(SharedDSP::BUTTON_GREEN_TABLE, TIMBRE_GREEN_PARAM);
		pressButton(SharedDSP::BUTTON_RED_TABLE, TIMBRE_RED_PARAM);
		pressButton(SharedDSP::BUTTON_RANGE, RANGE_PARAM);
		pressButton(SharedDSP::BUTTON_SHAPE, SHAPE_PARAM);
		pressButton(SharedDSP::BUTTON_MOD_TYPE, MOD_TYPE_PARAM);

		SharedDSP::Controls& c = controls;
		c.prin_coarse = params[PRIN_COARSE_PARAM].getValue();
		c.prin_fine = params[PRIN_FINE_PARAM].getValue();
		c.prin_fm = params[PRIN_FM_PARAM].getValue();
		c.prin_cv_amt = params[PRIN_CV_ATTEN_PARAM].getValue();
		c.morph = params[MORPH_PARAM].getValue();
		c.morph_amt = params[MORPH_ATTEN_PARAM].getValue();
		c.warp = params[WARP_PARAM].getValue();
		c.warp_amt = params[WARP_ATTEN_PARAM].getValue();
		c.mod_coarse = params[MOD_COARSE_PARAM].getValue();
		c.mod_fine = params[MOD_FINE_PARAM].getValue();
		c.mod_fm = params[MOD_FM_PARAM].getValue();
		c.mod_cv_amt = params[MOD_CV_ATTEN_PARAM].getValue();
		c.mod_index = params[MOD_INDEX_PARAM].getValue();
		c.mod_index_amt = params[MOD_INDEX_ATTEN_PARAM].getValue();

		c.prin_cv = inputs[PRIN_CV_INPUT].getVoltage();
		c.prin_fm_cv = inputs[PRIN_FM_INPUT].getVoltage();
		c.morph_cv = inputs[MORPH_CV_INPUT].getVoltage();
		c.warp_cv = inputs[WARP_CV_INPUT].getVoltage();
		c.mod_cv = inputs[MOD_CV_INPUT].getVoltage();
		c.mod_fm_cv = inputs[MOD_FM_INPUT].getVoltage();
		c.mod_index_cv = inputs[MOD_INDEX_CV_INPUT].getVoltage();

		const SharedDSP::Outputs out = instrument.Process(c);
		scope.Process(out.principal);

		outputs[PRIN_OUTPUT_1].setVoltage(5.f * out.principal);
		outputs[PRIN_OUTPUT_2].setVoltage(5.f * out.principal);
		outputs[MOD_AUDIO_OUTPUT].setVoltage(5.f * out.mod_audio);
		// The hardware's CV output is unipolar, roughly 0 to 8.6 V.
		outputs[MOD_CV_OUTPUT].setVoltage(8.6f * out.mod_cv);

		if (lightDivider.process()) {
			updateLights(args.sampleTime * lightDivider.getDivision());
			if (tone != instrument.GetTone())
				instrument.SetTone(tone);
		}
	}

	void pressButton(SharedDSP::Button button, ParamId param) {
		if (buttonTriggers[button].process(params[param].getValue() > 0.f))
			instrument.Press(button);
	}

	void updateLights(float dt) {
		const SharedDSP::Lights l = instrument.GetLights();
		lights[MORPH_GREEN_LIGHT].setBrightnessSmooth(l.morph_green, dt);
		lights[MORPH_RED_LIGHT].setBrightnessSmooth(l.morph_red, dt);
		// One orange LED for the modulation oscillator: lit on either side of zero.
		lights[MOD_OSC_LIGHT].setBrightnessSmooth(std::max(l.mod_osc_green, l.mod_osc_red), dt);
	}

	json_t* dataToJson() override {
		const SharedDSP::State s = instrument.GetState();
		json_t* root = json_object();
		json_object_set_new(root, "greenTable", json_integer(s.green_table));
		json_object_set_new(root, "redTable", json_integer(s.red_table));
		json_object_set_new(root, "rangeMode", json_integer(s.range));
		json_object_set_new(root, "shapeMode", json_integer(s.shape));
		json_object_set_new(root, "modTypeMask", json_integer(s.mod_type));
		json_object_set_new(root, "aaMode", json_integer(s.aa_mode));
		json_object_set_new(root, "eqLow", json_real(tone.low));
		json_object_set_new(root, "eqMid", json_real(tone.mid));
		json_object_set_new(root, "eqHigh", json_real(tone.high));
		json_object_set_new(root, "level", json_real(tone.level));
		return root;
	}

	void dataFromJson(json_t* root) override {
		// SetState() clamps, so a hand-edited patch can't do any harm.
		SharedDSP::State s = instrument.GetState();
		if (json_t* j = json_object_get(root, "greenTable"))
			s.green_table = json_integer_value(j);
		if (json_t* j = json_object_get(root, "redTable"))
			s.red_table = json_integer_value(j);
		if (json_t* j = json_object_get(root, "rangeMode"))
			s.range = json_integer_value(j);
		if (json_t* j = json_object_get(root, "shapeMode"))
			s.shape = json_integer_value(j);
		if (json_t* j = json_object_get(root, "modTypeMask"))
			s.mod_type = json_integer_value(j);
		if (json_t* j = json_object_get(root, "aaMode"))
			s.aa_mode = json_integer_value(j);
		instrument.SetState(s);

		readDb(root, "eqLow", tone.low);
		readDb(root, "eqMid", tone.mid);
		readDb(root, "eqHigh", tone.high);
		readDb(root, "level", tone.level);
	}

	static void readDb(json_t* root, const char* key, float& db) {
		const float range = SharedDSP::kToneRangeDb;
		if (json_t* j = json_object_get(root, key))
			db = clamp((float) json_number_value(j), -range, range);
	}

	void onReset(const ResetEvent& e) override {
		Module::onReset(e);
		tone = SharedDSP::Tone();
	}
};


/** A menu slider for one of the tone controls. */
struct DbSlider : ui::Slider {
	struct DbQuantity : Quantity {
		std::string label;
		float* db;

		void setValue(float value) override {
			*db = clamp(value, getMinValue(), getMaxValue());
		}
		float getValue() override {
			return *db;
		}
		float getMinValue() override {
			return -SharedDSP::kToneRangeDb;
		}
		float getMaxValue() override {
			return SharedDSP::kToneRangeDb;
		}
		float getDefaultValue() override {
			return 0.f;
		}
		std::string getDisplayValueString() override {
			return string::f("%+.1f", *db);
		}
		std::string getLabel() override {
			return label;
		}
		std::string getUnit() override {
			return " dB";
		}
	};

	DbSlider(const std::string& label, float* db) {
		DbQuantity* q = new DbQuantity;
		q->label = label;
		q->db = db;
		quantity = q;
		box.size.x = 220.f;
	}
	~DbSlider() {
		delete quantity;
	}
};


/** The modulation oscillator's LED. Rack's own orange is nearly yellow. */
struct OrangeLight : GrayModuleLightWidget {
	OrangeLight() {
		addBaseColor(nvgRGB(0xff, 0x7a, 0x10));
	}
};


/** The emulated OLED, mounted a quarter turn clockwise. */
struct OledWidget : Widget {
	// The hardware sends a frame over 400 kHz I2C, one byte per transaction,
	// which takes about 1/15 s. Nothing here can look smoother than it will.
	static constexpr double kFramePeriod = 1.0 / 15.0;

	TwistEurorack* module = NULL;
	OledBuffer oled;
	eurorack::ScreenInput in = {};
	double drawnAt = -INFINITY;

	void step() override {
		Widget::step();
		const double now = system::getTime();
		if (now - drawnAt < kFramePeriod)
			return;
		drawnAt = now;

		// Without a module this is the browser's preview, so show the defaults.
		if (module) {
			in.controls = module->controls;
			in.state = module->instrument.GetState();
			module->scope.Read(in.scope);
		}
		eurorack::DrawScreen(oled, in);
	}

	// Layer 1 stays lit when the room is dark.
	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1) {
			// The buffer is landscape: its left edge is at the top of the panel.
			const int w = OledBuffer::kHeight, h = OledBuffer::kWidth;
			const Vec px(box.size.x / w, box.size.y / h);
			nvgBeginPath(args.vg);
			for (int y = 0; y < h; y++) {
				for (int x = 0; x < w; x++) {
					const int start = x;
					while (x < w && oled.GetPixel(y, w - 1 - x))
						x++;
					if (x > start)
						nvgRect(args.vg, start * px.x, y * px.y, (x - start) * px.x, px.y);
				}
			}
			nvgFillColor(args.vg, nvgRGB(0xe6, 0xf2, 0xff));
			nvgFill(args.vg);
		}
		Widget::drawLayer(args, layer);
	}
};


struct TwistEurorackWidget : ModuleWidget {
	TwistEurorackWidget(TwistEurorack* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Panel.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		OledWidget* oled = createWidget<OledWidget>(mm2px(layout::OLED_POS));
		oled->box.size = mm2px(layout::OLED_SIZE);
		oled->module = module;
		addChild(oled);

		addChild(createLightCentered<MediumLight<GreenLight>>(mm2px(layout::LED_MORPH_GREEN), module, TwistEurorack::MORPH_GREEN_LIGHT));
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(layout::LED_MORPH_RED), module, TwistEurorack::MORPH_RED_LIGHT));
		addChild(createLightCentered<MediumLight<OrangeLight>>(mm2px(layout::LED_MOD_OSC), module, TwistEurorack::MOD_OSC_LIGHT));

		addParam(createParamCentered<RoundHugeBlackKnob>(mm2px(layout::MOD_COARSE), module, TwistEurorack::MOD_COARSE_PARAM));
		addParam(createParamCentered<RoundHugeBlackKnob>(mm2px(layout::PRIN_COARSE), module, TwistEurorack::PRIN_COARSE_PARAM));
		addParam(createParamCentered<Trimpot>(mm2px(layout::MOD_FINE), module, TwistEurorack::MOD_FINE_PARAM));
		addParam(createParamCentered<Trimpot>(mm2px(layout::PRIN_FINE), module, TwistEurorack::PRIN_FINE_PARAM));
		addParam(createParamCentered<RoundLargeBlackKnob>(mm2px(layout::MORPH), module, TwistEurorack::MORPH_PARAM));
		addParam(createParamCentered<RoundLargeBlackKnob>(mm2px(layout::MOD_INDEX), module, TwistEurorack::MOD_INDEX_PARAM));
		addParam(createParamCentered<RoundLargeBlackKnob>(mm2px(layout::WARP), module, TwistEurorack::WARP_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(mm2px(layout::MOD_CV_AMT), module, TwistEurorack::MOD_CV_ATTEN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(layout::MOD_FM), module, TwistEurorack::MOD_FM_PARAM));
		addParam(createParamCentered<Trimpot>(mm2px(layout::MOD_INDEX_AMT), module, TwistEurorack::MOD_INDEX_ATTEN_PARAM));
		addParam(createParamCentered<Trimpot>(mm2px(layout::MORPH_AMT), module, TwistEurorack::MORPH_ATTEN_PARAM));
		addParam(createParamCentered<Trimpot>(mm2px(layout::WARP_AMT), module, TwistEurorack::WARP_ATTEN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(layout::PRIN_FM), module, TwistEurorack::PRIN_FM_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(layout::PRIN_CV_AMT), module, TwistEurorack::PRIN_CV_ATTEN_PARAM));

		addParam(createParamCentered<VCVButton>(mm2px(layout::GREEN_TABLE), module, TwistEurorack::TIMBRE_GREEN_PARAM));
		addParam(createParamCentered<VCVButton>(mm2px(layout::RED_TABLE), module, TwistEurorack::TIMBRE_RED_PARAM));
		addParam(createParamCentered<VCVButton>(mm2px(layout::MOD_TYPE), module, TwistEurorack::MOD_TYPE_PARAM));
		addParam(createParamCentered<VCVButton>(mm2px(layout::RANGE), module, TwistEurorack::RANGE_PARAM));
		addParam(createParamCentered<VCVButton>(mm2px(layout::SHAPE), module, TwistEurorack::SHAPE_PARAM));

		addInput(createInputCentered<PJ301MPort>(mm2px(layout::MOD_CV_IN), module, TwistEurorack::MOD_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(layout::MOD_FM_IN), module, TwistEurorack::MOD_FM_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(layout::MOD_INDEX_IN), module, TwistEurorack::MOD_INDEX_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(layout::MORPH_IN), module, TwistEurorack::MORPH_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(layout::WARP_IN), module, TwistEurorack::WARP_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(layout::PRIN_FM_IN), module, TwistEurorack::PRIN_FM_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(layout::PRIN_CV_IN), module, TwistEurorack::PRIN_CV_INPUT));

		addOutput(createOutputCentered<PJ301MPort>(mm2px(layout::MOD_CV_OUT), module, TwistEurorack::MOD_CV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(layout::MOD_AUDIO_OUT), module, TwistEurorack::MOD_AUDIO_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(layout::PRIN_OUT_1), module, TwistEurorack::PRIN_OUTPUT_1));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(layout::PRIN_OUT_2), module, TwistEurorack::PRIN_OUTPUT_2));
	}

	void appendContextMenu(Menu* menu) override {
		TwistEurorack* module = getModule<TwistEurorack>();

		menu->addChild(new MenuSeparator);
		// The original is a digital instrument whose aliasing is part of its
		// character, so "off" is both the default and the faithful setting.
		menu->addChild(createIndexSubmenuItem("Anti-aliasing",
			{"Off (authentic)", "ADAA", "ADAA + 4x oversampling"},
			[module]() {
				return module->instrument.GetState().aa_mode;
			},
			[module](int i) {
				module->instrument.SetAaMode(i);
			}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Principal output (double-click to reset)"));
		menu->addChild(new DbSlider("Low (120 Hz)", &module->tone.low));
		menu->addChild(new DbSlider("Mid (800 Hz)", &module->tone.mid));
		menu->addChild(new DbSlider("High (5 kHz)", &module->tone.high));
		menu->addChild(new DbSlider("Level", &module->tone.level));
	}
};


Model* modelTwistEurorack = createModel<TwistEurorack, TwistEurorackWidget>("TwistEurorack");
